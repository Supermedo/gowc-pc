// SuperMedo God of War Collection PC - decompiled GOW1: CUDEString_userData (vt 0x4d87c8).
#include "gow1/fx/eval.h"
#include "gow1/assets/asset_path.h"
#include "gow1/fx/eval_run.h"
#include "gow1/fx/sound_params.h"
#include "gow1/fx/fx_vtables.h"

#include "gow1/core/reader.h"
#include "gow1/game/std_string.h"
#include "gow1/mem/heap.h"

namespace gowc::fx {


struct CudeString {
    bep<const void> vt;   // +0x00
    game::StdString a;    // +0x04  property 0x387380ba
    game::StdString b;    // +0x20  property 0xdcb67730
};
GOWC_OFFSET(CudeString, a, 0x04);
GOWC_OFFSET(CudeString, b, 0x20);
GOWC_SIZE(CudeString, 0x3c);

void cude_string_ctor(CudeString* self);
void cude_string_dtor(CudeString* self);
void cude_string_destroy(CudeString* self);
void cude_string_load(CudeString* self, EvalLoadCtx* ctx, u32);
u32 cude_string_serialize(CudeString* self, EvalBinWriter* w, void* helper);

// @gow1 004d87c8 @gow2 00513488
const EvalVt g_cude_string_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cude_string_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cude_string_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cude_string_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_nop12),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_864bf971),
        reinterpret_cast<EvalSlot>(cude_string_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_ude),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_nop12),
        reinterpret_cast<EvalSlot>(cude_string_eval),
    },
    reinterpret_cast<EvalSlot>(::gowc::sound::param_const_three),
    reinterpret_cast<EvalSlot>(cude_string_value),
    nullptr,
};

static const char kUnknown[] =
    "Unknown property 0x%08x in evaluator loader CUDEString_userData.\n";

// 7-bit packed length, then that many payload bytes - same shape as render::read_string.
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

// @gow1 002a37ac @gow2 001c3ffc @gow1 002a53e0 @gow2 001c5c30
void cude_string_ctor(CudeString* self) {
    self->vt = reinterpret_cast<const void*>(&g_cude_string_vt);
    game::construct(&self->a, "String");
    game::construct(&self->b, "");
}

// @gow1 002a3a78 @gow2 001c42c8
CudeString* cude_string_create(void* reader, u32 key, void* factories) {
    auto* self = static_cast<CudeString*>(mem::alloc(0x3c));
    cude_string_ctor(self);
    EvalLoadCtx ctx;
    ctx.reader = reader;
    ctx.factories = factories;
    ctx.flags = 0;
    cude_string_load(self, &ctx, key);
    return self;
}

// @gow1 00296518 @gow2 001b6d68 @gow1 00296700 @gow2 001b6f50
void cude_string_dtor(CudeString* self) {
    self->vt = reinterpret_cast<const void*>(&g_cude_string_vt);
    game::destruct(&self->b);
    game::destruct(&self->a);
    self->vt = &g_eval_base_vt;
}

// @gow1 0029661c @gow2 001b6e6c
void cude_string_destroy(CudeString* self) {
    cude_string_dtor(self);
    mem::free_checked(self);
}

// @gow1 002a3b2c @gow2 001c437c
void cude_string_load(CudeString* self, EvalLoadCtx* ctx, u32) {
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
            reader_assign_string(&self->a, r);
        } else if (u32(key) == 0xdcb67730) {
            reader_assign_string(&self->b, r);
        } else {
            assets::debug_log(kUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}

// @gow1 00297d10 @gow2 001b8560
u32 cude_string_serialize(CudeString* self, EvalBinWriter* w, void* helper) {
    return eval_serialize_header(self, 0x3c, w, helper) + u32(w->base);
}

}  // namespace gowc::fx
