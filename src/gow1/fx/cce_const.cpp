// SuperMedo God of War Collection PC - decompiled GOW1: CCEConst_color (vt 0x4d8d18).
#include "gow1/fx/eval.h"
#include "gow1/assets/asset_path.h"
#include "gow1/fx/sound_params.h"
#include "gow1/fx/fx_vtables.h"

#include "gow1/core/reader.h"
#include "gow1/mem/heap.h"

namespace gowc::fx {


struct CceConst {
    bep<const void> vt;   // +0x00
    be<f32> r, g, b, a;   // +0x04 .. +0x10  property 0xdcb67730
};
GOWC_OFFSET(CceConst, r, 0x04);
GOWC_SIZE(CceConst, 0x14);

void cce_const_load(CceConst* self, EvalLoadCtx* ctx, u32);
void cce_const_dtor(CceConst* self);
void cce_const_destroy(CceConst* self);
u32 cce_const_serialize(CceConst* self, EvalBinWriter* w, void* helper);

// @gow1 004d8d18 @gow2 005139d8
const EvalVt g_cce_const_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cce_const_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cce_const_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cce_const_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_nop10),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_f734ac54),
        reinterpret_cast<EvalSlot>(cce_const_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_color),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_nop10),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_copy4),
    },
    nullptr,
    nullptr,
    nullptr,
};

static const char kUnknown[] = "Unknown property 0x%08x in evaluator loader CCEConst_color.\n";

// @gow1 0028a480 @gow2 001aacd0
void cce_const_load(CceConst* self, EvalLoadCtx* ctx, u32) {
    auto* reader = static_cast<core::Reader*>(ctx->reader.get());
    be<u16> count;
    core::reader_read(reader, &count, 2);
    if (u16(count) == 0) return;
    u32 i = 0;
    do {
        be<u32> key;
        be<u16> size;
        core::reader_read(reader, &key, 4);
        core::reader_read(reader, &size, 2);
        if (u32(key) == 0xdcb67730) {
            be<f32> rgba[4];
            core::read_vec4(rgba, reader);
            self->r = rgba[0];
            self->g = rgba[1];
            self->b = rgba[2];
            self->a = rgba[3];
        } else {
            assets::debug_log(kUnknown, u32(key));
            core::reader_read(reader, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}

// @gow1 00292df8 @gow2 001b3648 @gow1 002845f4 @gow2 001a4e44
void cce_const_dtor(CceConst* self) {
    self->vt = reinterpret_cast<const void*>(&g_cce_const_vt);
    self->vt = &g_eval_base_vt;
}

// @gow1 00292dbc @gow2 001b360c
void cce_const_destroy(CceConst* self) {
    cce_const_dtor(self);
    mem::free_checked(self);
}

// @gow1 0029db18 @gow2 001be368
u32 cce_const_serialize(CceConst* self, EvalBinWriter* w, void* helper) {
    u32 start = eval_serialize_header(self, 0x14, w, helper);
    return start + u32(w->base);
}
}  // namespace gowc::fx
