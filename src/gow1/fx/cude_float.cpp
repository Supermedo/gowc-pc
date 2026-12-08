// SuperMedo God of War Collection PC - decompiled GOW1: CUDEFloat_userData (vt 0x4d8800).
#include "gow1/fx/eval.h"
#include "gow1/assets/asset_path.h"
#include "gow1/fx/sound_params.h"
#include "gow1/fx/fx_vtables.h"

#include "gow1/core/reader.h"
#include "gow1/game/std_string.h"
#include "gow1/mem/heap.h"

namespace gowc::fx {


struct CudeFloat {
    bep<const void> vt;         // +0x00
    game::StdString name;       // +0x04  property 0x387380ba
    SharedPtr<EvalBase> child;  // +0x20  property 0xdcb67730
};
GOWC_OFFSET(CudeFloat, name, 0x04);
GOWC_OFFSET(CudeFloat, child, 0x20);
GOWC_SIZE(CudeFloat, 0x28);

void cude_float_dtor(CudeFloat* self);
void cude_float_destroy(CudeFloat* self);
void cude_float_load(CudeFloat* self, EvalLoadCtx* ctx, u32 arg);
u32 cude_float_serialize(CudeFloat* self, EvalBinWriter* w, void* helper);

// @gow1 004d8800 @gow2 005134c0
const EvalVt g_cude_float_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cude_float_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cude_float_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cude_float_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_0c_at20),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_abc24ca4),
        reinterpret_cast<EvalSlot>(cude_float_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_ude),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_child_1c_at20),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_sso_data),
    },
    reinterpret_cast<EvalSlot>(::gowc::sound::param_const_one),
    reinterpret_cast<EvalSlot>(::gowc::sound::param_eval_child_to_float),
    nullptr,
};

static const char kUnknown[] =
    "Unknown property 0x%08x in evaluator loader CUDEFloat_userData.\n";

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

// In-place name reset used by CUDEFloat construction paths.
// @gow1 002b89ec @gow2 001d923c
void cude_float_set_name_float(CudeFloat* self) {
    self->vt = reinterpret_cast<const void*>(&g_cude_float_vt);
    game::StdString tmp;
    game::construct(&tmp, "Float");
    game::assign(&self->name, &tmp);
    game::destruct(&tmp);
}

// @gow1 002a34c4 @gow2 001c3d14
CudeFloat* cude_float_create(void* reader, u32 key, void* factories) {
    auto* self = static_cast<CudeFloat*>(mem::alloc(0x28));
    self->vt = reinterpret_cast<const void*>(&g_cude_float_vt);
    game::construct(&self->name, "_Float");
    self->child.px = nullptr;
    self->child.pn = nullptr;
    EvalLoadCtx ctx;
    ctx.reader = reader;
    ctx.factories = factories;
    ctx.flags = 0;
    cude_float_load(self, &ctx, key);
    return self;
}

// @gow1 00296b24 @gow2 001b7374 @gow1 00296c80 @gow2 001b74d0
void cude_float_dtor(CudeFloat* self) {
    self->vt = reinterpret_cast<const void*>(&g_cude_float_vt);
    release_eval(self->child);
    game::destruct(&self->name);
    self->vt = &g_eval_base_vt;
}

// @gow1 00296804 @gow2 001b7054 @gow1 002aa5c0 @gow2 001cae10
void cude_float_destroy(CudeFloat* self) {
    cude_float_dtor(self);
    mem::free_checked(self);
}

// @gow1 002ac814 @gow2 001cd064
void cude_float_load(CudeFloat* self, EvalLoadCtx* ctx, u32 arg) {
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
        if (u32(key) == 0x387380ba) {
            reader_assign_string(&self->name, r);
        } else if (u32(key) == 0xdcb67730) {
            if (u32(ctx->flags) & 1) {
            } else {
                be<u32> child_hash;
                core::reader_read(r, &child_hash, 4);
                auto* child = factory_create_child(ctx, 8, u32(child_hash), u16(size), arg);
                bind_shared_child(self->child, child, &g_eval_shared_float_vt);
            }
        } else {
            assets::debug_log(kUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}

// @gow1 00297fdc @gow2 001b882c
u32 cude_float_serialize(CudeFloat* self, EvalBinWriter* w, void* helper) {
    u32 start = eval_serialize_header(self, 0x28, w, helper);
    u8* img = w->buf.get() + start;
    if (EvalBase* child = self->child.px.get()) {
        eval_write_be_u32(img + 0x20, eval_serialize_child_tag(child, w, helper));
    }
    return start + u32(w->base);
}

}  // namespace gowc::fx
