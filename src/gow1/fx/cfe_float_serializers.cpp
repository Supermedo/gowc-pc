// SuperMedo God of War Collection PC - decompiled GOW1: CFE float evaluator serializers.
#include "gow1/fx/eval.h"
#include "gow1/assets/asset_path.h"
#include "gow1/fx/eval_run.h"
#include "gow1/fx/sound_params.h"
#include "gow1/fx/fx_vtables.h"

#include "gow1/core/reader.h"
#include "gow1/mem/heap.h"

namespace gowc::fx {


static void bind_float_child(SharedPtr<EvalBase>& slot, EvalLoadCtx* ctx, u16 size, u32 arg) {
    if (u32(ctx->flags) & 1) {
        return;
    }
    be<u32> child_hash;
    core::reader_read(static_cast<core::Reader*>(ctx->reader.get()), &child_hash, 4);
    auto* child = factory_create_child(ctx, 8, u32(child_hash), size, arg);
    bind_shared_child(slot, child, &g_eval_shared_float_vt);
}

// CFEClampMinMax_float (vt 0x4d8f28)
struct CfeClampMinMax {
    bep<const void> vt;
    SharedPtr<EvalBase> a;
    SharedPtr<EvalBase> b;
    SharedPtr<EvalBase> c;
};
GOWC_SIZE(CfeClampMinMax, 0x1c);
void cfe_clamp_min_max_dtor(CfeClampMinMax* self);
void cfe_clamp_min_max_destroy(CfeClampMinMax* self);
void cfe_clamp_min_max_load(CfeClampMinMax* self, EvalLoadCtx* ctx, u32 arg);
u32 cfe_clamp_min_max_serialize(CfeClampMinMax* self, EvalBinWriter* w, void* helper);
// @gow1 004d8f28 @gow2 00513be8
const EvalVt g_cfe_clamp_min_max_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cfe_clamp_min_max_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cfe_clamp_min_max_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cfe_clamp_min_max_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_three_0c),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_77796f8c),
        reinterpret_cast<EvalSlot>(cfe_clamp_min_max_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_float),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_three_1c),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_clamp3_evaluate),
    },
    nullptr,
    nullptr,
    nullptr,
};
// @gow1 002a6084 @gow2 001c68d4 @gow1 002a62dc @gow2 001c6b2c
void cfe_clamp_min_max_dtor(CfeClampMinMax* self) {
    self->vt = reinterpret_cast<const void*>(&g_cfe_clamp_min_max_vt);
    release_eval(self->c);
    release_eval(self->b);
    release_eval(self->a);
    self->vt = &g_eval_base_vt;
}
// @gow1 002a5e20 @gow2 001c6670
void cfe_clamp_min_max_destroy(CfeClampMinMax* self) {
    cfe_clamp_min_max_dtor(self);
    mem::free_checked(self);
}
// @gow1 002b4218 @gow2 001d4a68
void cfe_clamp_min_max_load(CfeClampMinMax* self, EvalLoadCtx* ctx, u32 arg) {
    static const char kUnknown[] =
        "Unknown property 0x%08x in evaluator loader CFEClampMinMax_float.\n";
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
            bind_float_child(self->a, ctx, u16(size), arg);
        } else if (u32(key) == 0x99365b30) {
            bind_float_child(self->b, ctx, u16(size), arg);
        } else if (u32(key) == 0xa53b6469) {
            bind_float_child(self->c, ctx, u16(size), arg);
        } else {
            assets::debug_log(kUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}
// @gow1 0029f650 @gow2 001bfea0
u32 cfe_clamp_min_max_serialize(CfeClampMinMax* self, EvalBinWriter* w, void* helper) {
    u32 start = eval_serialize_header(self, 0x1c, w, helper);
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
    return start + u32(w->base);
}

// CFERandomBinary_float (vt 0x4d8f58)
struct CfeRandomBinary {
    bep<const void> vt;
    SharedPtr<EvalBase> a;
    SharedPtr<EvalBase> b;
};
GOWC_SIZE(CfeRandomBinary, 0x14);
void cfe_random_binary_dtor(CfeRandomBinary* self);
void cfe_random_binary_destroy(CfeRandomBinary* self);
void cfe_random_binary_load(CfeRandomBinary* self, EvalLoadCtx* ctx, u32 arg);
u32 cfe_random_binary_serialize(CfeRandomBinary* self, EvalBinWriter* w, void* helper);
// @gow1 004d8f58 @gow2 00513c18
const EvalVt g_cfe_random_binary_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cfe_random_binary_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cfe_random_binary_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cfe_random_binary_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_two_0c),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_5698fee1),
        reinterpret_cast<EvalSlot>(cfe_random_binary_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_float),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_two_1c),
        reinterpret_cast<EvalSlot>(cfe_random_binary_eval),
    },
    nullptr,
    nullptr,
    nullptr,
};
// @gow1 002a66ec @gow2 001c6f3c @gow1 002a6898 @gow2 001c70e8
void cfe_random_binary_dtor(CfeRandomBinary* self) {
    self->vt = reinterpret_cast<const void*>(&g_cfe_random_binary_vt);
    release_eval(self->b);
    release_eval(self->a);
    self->vt = &g_eval_base_vt;
}
// @gow1 002a6534 @gow2 001c6d84
void cfe_random_binary_destroy(CfeRandomBinary* self) {
    cfe_random_binary_dtor(self);
    mem::free_checked(self);
}
// @gow1 002b4674 @gow2 001d4ec4
void cfe_random_binary_load(CfeRandomBinary* self, EvalLoadCtx* ctx, u32 arg) {
    static const char kUnknown[] =
        "Unknown property 0x%08x in evaluator loader CFERandomBinary_float.\n";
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
        if (u32(key) == 0xf5dc1850) {
            bind_float_child(self->a, ctx, u16(size), arg);
        } else if (u32(key) == 0x6cd549ea) {
            bind_float_child(self->b, ctx, u16(size), arg);
        } else {
            assets::debug_log(kUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}
// @gow1 0029f990 @gow2 001c01e0
u32 cfe_random_binary_serialize(CfeRandomBinary* self, EvalBinWriter* w, void* helper) {
    u32 start = eval_serialize_header(self, 0x14, w, helper);
    u8* img = w->buf.get() + start;
    if (EvalBase* child = self->a.px.get()) {
        eval_write_be_u32(img + 0x4, eval_serialize_child_tag(child, w, helper));
    }
    if (EvalBase* child = self->b.px.get()) {
        eval_write_be_u32(img + 0xc, eval_serialize_child_tag(child, w, helper));
    }
    return start + u32(w->base);
}

// CFEInitialRandomBinary_float (vt 0x4d8f88)
struct CfeInitialRandomBinary {
    bep<const void> vt;
    SharedPtr<EvalBase> a;
    SharedPtr<EvalBase> b;
    u8 _pad[4];
};
GOWC_SIZE(CfeInitialRandomBinary, 0x18);
void cfe_initial_random_binary_dtor(CfeInitialRandomBinary* self);
void cfe_initial_random_binary_destroy(CfeInitialRandomBinary* self);
void cfe_initial_random_binary_load(CfeInitialRandomBinary* self, EvalLoadCtx* ctx, u32 arg);
u32 cfe_initial_random_binary_serialize(CfeInitialRandomBinary* self, EvalBinWriter* w, void* helper);
// @gow1 004d8f88 @gow2 00513c48
const EvalVt g_cfe_initial_random_binary_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cfe_initial_random_binary_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cfe_initial_random_binary_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cfe_initial_random_binary_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_two_0c),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_639eba9c),
        reinterpret_cast<EvalSlot>(cfe_initial_random_binary_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_float),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_coin_flip_write),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_load_float_14),
    },
    nullptr,
    nullptr,
    nullptr,
};
// @gow1 002a6bfc @gow2 001c744c @gow1 002a6da8 @gow2 001c75f8
void cfe_initial_random_binary_dtor(CfeInitialRandomBinary* self) {
    self->vt = reinterpret_cast<const void*>(&g_cfe_initial_random_binary_vt);
    release_eval(self->b);
    release_eval(self->a);
    self->vt = &g_eval_base_vt;
}
// @gow1 002a6a44 @gow2 001c7294
void cfe_initial_random_binary_destroy(CfeInitialRandomBinary* self) {
    cfe_initial_random_binary_dtor(self);
    mem::free_checked(self);
}
// @gow1 002b4a08 @gow2 001d5258
void cfe_initial_random_binary_load(CfeInitialRandomBinary* self, EvalLoadCtx* ctx, u32 arg) {
    static const char kUnknown[] =
        "Unknown property 0x%08x in evaluator loader CFEInitialRandomBinary_float.\n";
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
        if (u32(key) == 0xf5dc1850) {
            bind_float_child(self->a, ctx, u16(size), arg);
        } else if (u32(key) == 0x6cd549ea) {
            bind_float_child(self->b, ctx, u16(size), arg);
        } else {
            assets::debug_log(kUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}
// @gow1 0029fc20 @gow2 001c0470
u32 cfe_initial_random_binary_serialize(CfeInitialRandomBinary* self, EvalBinWriter* w, void* helper) {
    u32 start = eval_serialize_header(self, 0x18, w, helper);
    u8* img = w->buf.get() + start;
    if (EvalBase* child = self->a.px.get()) {
        eval_write_be_u32(img + 0x4, eval_serialize_child_tag(child, w, helper));
    }
    if (EvalBase* child = self->b.px.get()) {
        eval_write_be_u32(img + 0xc, eval_serialize_child_tag(child, w, helper));
    }
    return start + u32(w->base);
}

// CFESplineCR4_float (vt 0x4d8fb8)
struct CfeSplineCr4 {
    bep<const void> vt;
    SharedPtr<EvalBase> a;
    SharedPtr<EvalBase> b;
    SharedPtr<EvalBase> c;
    SharedPtr<EvalBase> d;
    SharedPtr<EvalBase> e;
    SharedPtr<EvalBase> f;
    SharedPtr<EvalBase> g;
    SharedPtr<EvalBase> h;
    SharedPtr<EvalBase> i;
};
GOWC_SIZE(CfeSplineCr4, 0x4c);
void cfe_spline_cr4_dtor(CfeSplineCr4* self);
void cfe_spline_cr4_destroy(CfeSplineCr4* self);
void cfe_spline_cr4_load(CfeSplineCr4* self, EvalLoadCtx* ctx, u32 arg);
u32 cfe_spline_cr4_serialize(CfeSplineCr4* self, EvalBinWriter* w, void* helper);
// @gow1 004d8fb8 @gow2 00513c78
const EvalVt g_cfe_spline_cr4_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cfe_spline_cr4_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cfe_spline_cr4_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cfe_spline_cr4_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_nine_0c),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_e8e9204d),
        reinterpret_cast<EvalSlot>(cfe_spline_cr4_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_float),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_nine_1c),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_catmull4_evaluate),
    },
    nullptr,
    nullptr,
    nullptr,
};
// @gow1 002a75c0 @gow2 001c7e10 @gow1 002a7c20 @gow2 001c8470
void cfe_spline_cr4_dtor(CfeSplineCr4* self) {
    self->vt = reinterpret_cast<const void*>(&g_cfe_spline_cr4_vt);
    release_eval(self->i);
    release_eval(self->h);
    release_eval(self->g);
    release_eval(self->f);
    release_eval(self->e);
    release_eval(self->d);
    release_eval(self->c);
    release_eval(self->b);
    release_eval(self->a);
    self->vt = &g_eval_base_vt;
}
// @gow1 002a6f54 @gow2 001c77a4
void cfe_spline_cr4_destroy(CfeSplineCr4* self) {
    cfe_spline_cr4_dtor(self);
    mem::free_checked(self);
}
// @gow1 002b4d98 @gow1 002b4f1c @gow2 001d55e8  (GOW2 has the two GOW1 pieces as one function, the same code)
void cfe_spline_cr4_load(CfeSplineCr4* self, EvalLoadCtx* ctx, u32 arg) {
    static const char kUnknown[] =
        "Unknown property 0x%08x in evaluator loader CFESplineCR4_float.\n";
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
        switch (u32(key)) {
        case 0x44c4e134: bind_float_child(self->a, ctx, u16(size), arg); break;
        case 0x04dc2814: bind_float_child(self->b, ctx, u16(size), arg); break;
        case 0xddcdb08e: bind_float_child(self->c, ctx, u16(size), arg); break;
        case 0x9dd579ae: bind_float_child(self->d, ctx, u16(size), arg); break;
        case 0xaaca8018: bind_float_child(self->e, ctx, u16(size), arg); break;
        case 0xead24938: bind_float_child(self->f, ctx, u16(size), arg); break;
        case 0x34ae15bb: bind_float_child(self->g, ctx, u16(size), arg); break;
        case 0x74b6dc9b: bind_float_child(self->h, ctx, u16(size), arg); break;
        case 0x19e91dd3: bind_float_child(self->i, ctx, u16(size), arg); break;
        default:
            assets::debug_log(kUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
            break;
        }
        ++i;
    } while (u16(count) != i);
}
// @gow1 0029fed0 @gow2 001c0720
u32 cfe_spline_cr4_serialize(CfeSplineCr4* self, EvalBinWriter* w, void* helper) {
    u32 start = eval_serialize_header(self, 0x4c, w, helper);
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
        eval_write_be_u32(img + 0x1c, eval_serialize_child_tag(child, w, helper));
    }
    if (EvalBase* child = self->e.px.get()) {
        eval_write_be_u32(img + 0x24, eval_serialize_child_tag(child, w, helper));
    }
    if (EvalBase* child = self->f.px.get()) {
        eval_write_be_u32(img + 0x2c, eval_serialize_child_tag(child, w, helper));
    }
    if (EvalBase* child = self->g.px.get()) {
        eval_write_be_u32(img + 0x34, eval_serialize_child_tag(child, w, helper));
    }
    if (EvalBase* child = self->h.px.get()) {
        eval_write_be_u32(img + 0x3c, eval_serialize_child_tag(child, w, helper));
    }
    if (EvalBase* child = self->i.px.get()) {
        eval_write_be_u32(img + 0x44, eval_serialize_child_tag(child, w, helper));
    }
    return start + u32(w->base);
}

// CFESplineCR3_float (vt 0x4d8fe8)
struct CfeSplineCr3 {
    bep<const void> vt;
    SharedPtr<EvalBase> a;
    SharedPtr<EvalBase> b;
    SharedPtr<EvalBase> c;
    SharedPtr<EvalBase> d;
    SharedPtr<EvalBase> e;
    SharedPtr<EvalBase> f;
    SharedPtr<EvalBase> g;
};
GOWC_SIZE(CfeSplineCr3, 0x3c);
void cfe_spline_cr3_dtor(CfeSplineCr3* self);
void cfe_spline_cr3_destroy(CfeSplineCr3* self);
void cfe_spline_cr3_load(CfeSplineCr3* self, EvalLoadCtx* ctx, u32 arg);
u32 cfe_spline_cr3_serialize(CfeSplineCr3* self, EvalBinWriter* w, void* helper);
// @gow1 004d8fe8 @gow2 00513ca8
const EvalVt g_cfe_spline_cr3_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cfe_spline_cr3_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cfe_spline_cr3_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cfe_spline_cr3_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_seven_0c),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_2d4e1ec3),
        reinterpret_cast<EvalSlot>(cfe_spline_cr3_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_float),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_seven_1c),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_catmull3_evaluate),
    },
    nullptr,
    nullptr,
    nullptr,
};
// @gow1 002a8794 @gow2 001c8fe4 @gow1 002a8c9c @gow2 001c94ec
void cfe_spline_cr3_dtor(CfeSplineCr3* self) {
    self->vt = reinterpret_cast<const void*>(&g_cfe_spline_cr3_vt);
    release_eval(self->g);
    release_eval(self->f);
    release_eval(self->e);
    release_eval(self->d);
    release_eval(self->c);
    release_eval(self->b);
    release_eval(self->a);
    self->vt = &g_eval_base_vt;
}
// @gow1 002a8280 @gow2 001c8ad0
void cfe_spline_cr3_destroy(CfeSplineCr3* self) {
    cfe_spline_cr3_dtor(self);
    mem::free_checked(self);
}
// @gow1 002b5738 @gow2 001d5f88
void cfe_spline_cr3_load(CfeSplineCr3* self, EvalLoadCtx* ctx, u32 arg) {
    static const char kUnknown[] =
        "Unknown property 0x%08x in evaluator loader CFESplineCR3_float.\n";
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
        switch (u32(key)) {
        case 0x44c4e134: bind_float_child(self->a, ctx, u16(size), arg); break;
        case 0x04dc2814: bind_float_child(self->b, ctx, u16(size), arg); break;
        case 0xddcdb08e: bind_float_child(self->c, ctx, u16(size), arg); break;
        case 0x9dd579ae: bind_float_child(self->d, ctx, u16(size), arg); break;
        case 0xaaca8018: bind_float_child(self->e, ctx, u16(size), arg); break;
        case 0xead24938: bind_float_child(self->f, ctx, u16(size), arg); break;
        case 0x19e91dd3: bind_float_child(self->g, ctx, u16(size), arg); break;
        default:
            assets::debug_log(kUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
            break;
        }
        ++i;
    } while (u16(count) != i);
}
// @gow1 002a03f8 @gow2 001c0c48
u32 cfe_spline_cr3_serialize(CfeSplineCr3* self, EvalBinWriter* w, void* helper) {
    u32 start = eval_serialize_header(self, 0x3c, w, helper);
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
        eval_write_be_u32(img + 0x1c, eval_serialize_child_tag(child, w, helper));
    }
    if (EvalBase* child = self->e.px.get()) {
        eval_write_be_u32(img + 0x24, eval_serialize_child_tag(child, w, helper));
    }
    if (EvalBase* child = self->f.px.get()) {
        eval_write_be_u32(img + 0x2c, eval_serialize_child_tag(child, w, helper));
    }
    if (EvalBase* child = self->g.px.get()) {
        eval_write_be_u32(img + 0x34, eval_serialize_child_tag(child, w, helper));
    }
    return start + u32(w->base);
}

// CFESin_float (vt 0x4d9018)
struct CfeSin {
    bep<const void> vt;
    be<f32> p0;                      // +0x04  0x58c3c196
    be<f32> p1;                      // +0x08  0x85f839e1
    be<f32> p2;                      // +0x0c  0xe2b5c565
    be<f32> p3;                      // +0x10  0x707cf9cf
    be<f32> p4;                      // +0x14  0x7c92c27c
    SharedPtr<EvalBase> child;       // +0x18  0x19e91dd3
};
GOWC_SIZE(CfeSin, 0x20);
void cfe_sin_dtor(CfeSin* self);
void cfe_sin_destroy(CfeSin* self);
void cfe_sin_load(CfeSin* self, EvalLoadCtx* ctx, u32 arg);
u32 cfe_sin_serialize(CfeSin* self, EvalBinWriter* w, void* helper);
// @gow1 004d9018 @gow2 00513cd8
const EvalVt g_cfe_sin_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cfe_sin_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cfe_sin_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cfe_sin_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_0c_at18),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_4ba4f69f),
        reinterpret_cast<EvalSlot>(cfe_sin_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_float),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_1c_at18),
        reinterpret_cast<EvalSlot>(cfe_sine_eval),
    },
    nullptr,
    nullptr,
    nullptr,
};
// @gow1 002a92a4 @gow2 001c9af4 @gow1 002a9398 @gow2 001c9be8
void cfe_sin_dtor(CfeSin* self) {
    self->vt = reinterpret_cast<const void*>(&g_cfe_sin_vt);
    release_eval(self->child);
    self->vt = &g_eval_base_vt;
}
// @gow1 002a91a4 @gow2 001c99f4
void cfe_sin_destroy(CfeSin* self) {
    cfe_sin_dtor(self);
    mem::free_checked(self);
}
// @gow1 002b5eec @gow2 001d673c
void cfe_sin_load(CfeSin* self, EvalLoadCtx* ctx, u32 arg) {
    static const char kUnknown[] =
        "Unknown property 0x%08x in evaluator loader CFESin_float.\n";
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
        if (u32(key) == 0x58c3c196) {
            be<f32> v;
            core::reader_read(r, &v, 4);
            self->p0 = v;
        } else if (u32(key) == 0x85f839e1) {
            be<f32> v;
            core::reader_read(r, &v, 4);
            self->p1 = v;
        } else if (u32(key) == 0xe2b5c565) {
            be<f32> v;
            core::reader_read(r, &v, 4);
            self->p2 = v;
        } else if (u32(key) == 0x707cf9cf) {
            be<f32> v;
            core::reader_read(r, &v, 4);
            self->p3 = v;
        } else if (u32(key) == 0x7c92c27c) {
            be<f32> v;
            core::reader_read(r, &v, 4);
            self->p4 = v;
        } else if (u32(key) == 0x19e91dd3) {
            bind_float_child(self->child, ctx, u16(size), arg);
        } else {
            assets::debug_log(kUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}
// @gow1 002a09f8 @gow2 001c1248
u32 cfe_sin_serialize(CfeSin* self, EvalBinWriter* w, void* helper) {
    u32 start = eval_serialize_header(self, 0x20, w, helper);
    u8* img = w->buf.get() + start;
    if (EvalBase* child = self->child.px.get()) {
        eval_write_be_u32(img + 0x18, eval_serialize_child_tag(child, w, helper));
    }
    return start + u32(w->base);
}

// CFEKeepInitial_float (vt 0x4d9078)
struct CfeKeepInitial {
    bep<const void> vt;
    SharedPtr<EvalBase> a;
    u8 _pad[4];
};
GOWC_SIZE(CfeKeepInitial, 0x10);
void cfe_keep_initial_dtor(CfeKeepInitial* self);
void cfe_keep_initial_destroy(CfeKeepInitial* self);
void cfe_keep_initial_load(CfeKeepInitial* self, EvalLoadCtx* ctx, u32 arg);
u32 cfe_keep_initial_serialize(CfeKeepInitial* self, EvalBinWriter* w, void* helper);
// @gow1 004d9078 @gow2 00513d38
const EvalVt g_cfe_keep_initial_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cfe_keep_initial_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cfe_keep_initial_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cfe_keep_initial_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_0c_at04),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_84659304),
        reinterpret_cast<EvalSlot>(cfe_keep_initial_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_float),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_eval_write),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_load_float_0c),
    },
    nullptr,
    nullptr,
    nullptr,
};
// @gow1 002a95f0 @gow2 001c9e40 @gow1 002a96e4 @gow2 001c9f34
void cfe_keep_initial_dtor(CfeKeepInitial* self) {
    self->vt = reinterpret_cast<const void*>(&g_cfe_keep_initial_vt);
    release_eval(self->a);
    self->vt = &g_eval_base_vt;
}
// @gow1 002a94f0 @gow2 001c9d40
void cfe_keep_initial_destroy(CfeKeepInitial* self) {
    cfe_keep_initial_dtor(self);
    mem::free_checked(self);
}
// @gow1 002b6294 @gow2 001d6ae4
void cfe_keep_initial_load(CfeKeepInitial* self, EvalLoadCtx* ctx, u32 arg) {
    static const char kUnknown[] =
        "Unknown property 0x%08x in evaluator loader CFEKeepInitial_float.\n";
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
            bind_float_child(self->a, ctx, u16(size), arg);
        } else {
            assets::debug_log(kUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}
// @gow1 002a0e04 @gow2 001c1654
u32 cfe_keep_initial_serialize(CfeKeepInitial* self, EvalBinWriter* w, void* helper) {
    u32 start = eval_serialize_header(self, 0x10, w, helper);
    u8* img = w->buf.get() + start;
    if (EvalBase* child = self->a.px.get()) {
        eval_write_be_u32(img + 0x4, eval_serialize_child_tag(child, w, helper));
    }
    return start + u32(w->base);
}

// CFEGaussianRandom_float (vt 0x4d90a8)
struct CfeGaussianRandom {
    bep<const void> vt;
    SharedPtr<EvalBase> a;
    SharedPtr<EvalBase> b;
};
GOWC_SIZE(CfeGaussianRandom, 0x14);
void cfe_gaussian_random_dtor(CfeGaussianRandom* self);
void cfe_gaussian_random_destroy(CfeGaussianRandom* self);
void cfe_gaussian_random_load(CfeGaussianRandom* self, EvalLoadCtx* ctx, u32 arg);
u32 cfe_gaussian_random_serialize(CfeGaussianRandom* self, EvalBinWriter* w, void* helper);
// @gow1 004d90a8 @gow2 00513d68
const EvalVt g_cfe_gaussian_random_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cfe_gaussian_random_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cfe_gaussian_random_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cfe_gaussian_random_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_two_0c),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_c4d0ef7a),
        reinterpret_cast<EvalSlot>(cfe_gaussian_random_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_float),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_two_1c),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_rand_pair_apply),
    },
    nullptr,
    nullptr,
    nullptr,
};
// @gow1 002a9990 @gow2 001ca1e0 @gow1 002a9b3c @gow2 001ca38c
void cfe_gaussian_random_dtor(CfeGaussianRandom* self) {
    self->vt = reinterpret_cast<const void*>(&g_cfe_gaussian_random_vt);
    release_eval(self->b);
    release_eval(self->a);
    self->vt = &g_eval_base_vt;
}
// @gow1 002a97d8 @gow2 001ca028
void cfe_gaussian_random_destroy(CfeGaussianRandom* self) {
    cfe_gaussian_random_dtor(self);
    mem::free_checked(self);
}
// @gow1 002b6548 @gow1 002b66a0 @gow2 001d6d98  (GOW2: 0x2b68d8's code with this loader's string)
void cfe_gaussian_random_load(CfeGaussianRandom* self, EvalLoadCtx* ctx, u32 arg) {
    static const char kUnknown[] =
        "Unknown property 0x%08x in evaluator loader CFEGaussianRandom_float.\n";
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
        if (u32(key) == 0xd0ca408e) {
            bind_float_child(self->a, ctx, u16(size), arg);
        } else if (u32(key) == 0xbbb90070) {
            bind_float_child(self->b, ctx, u16(size), arg);
        } else {
            assets::debug_log(kUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}
// @gow1 002a1000 @gow2 001c1850
u32 cfe_gaussian_random_serialize(CfeGaussianRandom* self, EvalBinWriter* w, void* helper) {
    u32 start = eval_serialize_header(self, 0x14, w, helper);
    u8* img = w->buf.get() + start;
    if (EvalBase* child = self->a.px.get()) {
        eval_write_be_u32(img + 0x4, eval_serialize_child_tag(child, w, helper));
    }
    if (EvalBase* child = self->b.px.get()) {
        eval_write_be_u32(img + 0xc, eval_serialize_child_tag(child, w, helper));
    }
    return start + u32(w->base);
}

// CFEInitialGaussianRandom_float (vt 0x4d90d8)
struct CfeInitialGaussianRandom {
    bep<const void> vt;
    SharedPtr<EvalBase> a;
    SharedPtr<EvalBase> b;
    u8 _pad[4];
};
GOWC_SIZE(CfeInitialGaussianRandom, 0x18);
void cfe_initial_gaussian_random_dtor(CfeInitialGaussianRandom* self);
void cfe_initial_gaussian_random_destroy(CfeInitialGaussianRandom* self);
void cfe_initial_gaussian_random_load(CfeInitialGaussianRandom* self, EvalLoadCtx* ctx, u32 arg);
u32 cfe_initial_gaussian_random_serialize(CfeInitialGaussianRandom* self, EvalBinWriter* w, void* helper);
// @gow1 004d90d8 @gow2 00513d98
const EvalVt g_cfe_initial_gaussian_random_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cfe_initial_gaussian_random_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cfe_initial_gaussian_random_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cfe_initial_gaussian_random_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_two_0c),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_2ff0584e),
        reinterpret_cast<EvalSlot>(cfe_initial_gaussian_random_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_float),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_rand_range_write),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_load_float_14),
    },
    nullptr,
    nullptr,
    nullptr,
};
// @gow1 002a9c40 @gow2 001ca490 @gow1 002b9dbc @gow2 001da60c
void cfe_initial_gaussian_random_dtor(CfeInitialGaussianRandom* self) {
    self->vt = reinterpret_cast<const void*>(&g_cfe_initial_gaussian_random_vt);
    release_eval(self->b);
    release_eval(self->a);
    self->vt = &g_eval_base_vt;
}
// @gow1 002baaf4 @gow2 001db344
void cfe_initial_gaussian_random_destroy(CfeInitialGaussianRandom* self) {
    cfe_initial_gaussian_random_dtor(self);
    mem::free_checked(self);
}
// @gow1 002b68d8 @gow2 001d7128
void cfe_initial_gaussian_random_load(CfeInitialGaussianRandom* self, EvalLoadCtx* ctx, u32 arg) {
    static const char kUnknown[] =
        "Unknown property 0x%08x in evaluator loader CFEInitialGaussianRandom_float.\n";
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
        if (u32(key) == 0xd0ca408e) {
            bind_float_child(self->a, ctx, u16(size), arg);
        } else if (u32(key) == 0xbbb90070) {
            bind_float_child(self->b, ctx, u16(size), arg);
        } else {
            assets::debug_log(kUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}
// @gow1 002a1290 @gow2 001c1ae0
u32 cfe_initial_gaussian_random_serialize(CfeInitialGaussianRandom* self, EvalBinWriter* w, void* helper) {
    u32 start = eval_serialize_header(self, 0x18, w, helper);
    u8* img = w->buf.get() + start;
    if (EvalBase* child = self->a.px.get()) {
        eval_write_be_u32(img + 0x4, eval_serialize_child_tag(child, w, helper));
    }
    if (EvalBase* child = self->b.px.get()) {
        eval_write_be_u32(img + 0xc, eval_serialize_child_tag(child, w, helper));
    }
    return start + u32(w->base);
}

// CFERandomV_float (vt 0x4d91c8)
struct CfeRandomV {
    bep<const void> vt;
    SharedPtr<EvalBase> a;
    SharedPtr<EvalBase> b;
};
GOWC_SIZE(CfeRandomV, 0x14);
void cfe_random_v_dtor(CfeRandomV* self);
void cfe_random_v_destroy(CfeRandomV* self);
void cfe_random_v_load(CfeRandomV* self, EvalLoadCtx* ctx, u32 arg);
u32 cfe_random_v_serialize(CfeRandomV* self, EvalBinWriter* w, void* helper);
// @gow1 004d91c8 @gow2 00513e88
const EvalVt g_cfe_random_v_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cfe_random_v_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cfe_random_v_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cfe_random_v_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_two_0c),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_7595c9d3),
        reinterpret_cast<EvalSlot>(cfe_random_v_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_float),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_two_1c),
        reinterpret_cast<EvalSlot>(cfe_random_v_eval),
    },
    nullptr,
    nullptr,
    nullptr,
};
// @gow1 002a9ea0 @gow2 001ca6f0 @gow1 002bc7dc @gow2 001dd02c
void cfe_random_v_dtor(CfeRandomV* self) {
    self->vt = reinterpret_cast<const void*>(&g_cfe_random_v_vt);
    release_eval(self->b);
    release_eval(self->a);
    self->vt = &g_eval_base_vt;
}
// @gow1 002a9e2c @gow2 001ca67c
void cfe_random_v_destroy(CfeRandomV* self) {
    cfe_random_v_dtor(self);
    mem::free_checked(self);
}
// @gow1 002b6c68 @gow2 001d74b8
void cfe_random_v_load(CfeRandomV* self, EvalLoadCtx* ctx, u32 arg) {
    static const char kUnknown[] =
        "Unknown property 0x%08x in evaluator loader CFERandomV_float.\n";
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
        if (u32(key) == 0x2aa88bcf) {
            bind_float_child(self->a, ctx, u16(size), arg);
        } else if (u32(key) == 0xde09f15b) {
            bind_float_child(self->b, ctx, u16(size), arg);
        } else {
            assets::debug_log(kUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}
// @gow1 002a1abc @gow2 001c230c
u32 cfe_random_v_serialize(CfeRandomV* self, EvalBinWriter* w, void* helper) {
    u32 start = eval_serialize_header(self, 0x14, w, helper);
    u8* img = w->buf.get() + start;
    if (EvalBase* child = self->a.px.get()) {
        eval_write_be_u32(img + 0x4, eval_serialize_child_tag(child, w, helper));
    }
    if (EvalBase* child = self->b.px.get()) {
        eval_write_be_u32(img + 0xc, eval_serialize_child_tag(child, w, helper));
    }
    return start + u32(w->base);
}

// CFEInitialRandomV_float (vt 0x4d91f8)
struct CfeInitialRandomV {
    bep<const void> vt;
    SharedPtr<EvalBase> a;
    SharedPtr<EvalBase> b;
    u8 _pad[4];
};
GOWC_SIZE(CfeInitialRandomV, 0x18);
void cfe_initial_random_v_dtor(CfeInitialRandomV* self);
void cfe_initial_random_v_destroy(CfeInitialRandomV* self);
void cfe_initial_random_v_load(CfeInitialRandomV* self, EvalLoadCtx* ctx, u32 arg);
u32 cfe_initial_random_v_serialize(CfeInitialRandomV* self, EvalBinWriter* w, void* helper);
// @gow1 004d91f8 @gow2 00513eb8
const EvalVt g_cfe_initial_random_v_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cfe_initial_random_v_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cfe_initial_random_v_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cfe_initial_random_v_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_two_0c),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_f622efc3),
        reinterpret_cast<EvalSlot>(cfe_initial_random_v_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_float),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_rand_unit_span_write),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_load_float_14),
    },
    nullptr,
    nullptr,
    nullptr,
};
// @gow1 002a9efc @gow2 001ca74c @gow1 002bba60 @gow2 001dc2b0
void cfe_initial_random_v_dtor(CfeInitialRandomV* self) {
    self->vt = reinterpret_cast<const void*>(&g_cfe_initial_random_v_vt);
    release_eval(self->b);
    release_eval(self->a);
    self->vt = &g_eval_base_vt;
}
// @gow1 002b9764 @gow2 001d9fb4
void cfe_initial_random_v_destroy(CfeInitialRandomV* self) {
    cfe_initial_random_v_dtor(self);
    mem::free_checked(self);
}
// @gow1 002b6ffc @gow2 001d784c
void cfe_initial_random_v_load(CfeInitialRandomV* self, EvalLoadCtx* ctx, u32 arg) {
    static const char kUnknown[] =
        "Unknown property 0x%08x in evaluator loader CFEInitialRandomV_float.\n";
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
        if (u32(key) == 0x2aa88bcf) {
            bind_float_child(self->a, ctx, u16(size), arg);
        } else if (u32(key) == 0xde09f15b) {
            bind_float_child(self->b, ctx, u16(size), arg);
        } else {
            assets::debug_log(kUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}
// @gow1 002a1d48 @gow2 001c2598
u32 cfe_initial_random_v_serialize(CfeInitialRandomV* self, EvalBinWriter* w, void* helper) {
    u32 start = eval_serialize_header(self, 0x18, w, helper);
    u8* img = w->buf.get() + start;
    if (EvalBase* child = self->a.px.get()) {
        eval_write_be_u32(img + 0x4, eval_serialize_child_tag(child, w, helper));
    }
    if (EvalBase* child = self->b.px.get()) {
        eval_write_be_u32(img + 0xc, eval_serialize_child_tag(child, w, helper));
    }
    return start + u32(w->base);
}

// CFEMathOperator_float (vt 0x4d9288)
struct CfeMathOperator {
    bep<const void> vt;
    be<u32> op;
    SharedPtr<EvalBase> lhs;
    SharedPtr<EvalBase> rhs;
};
GOWC_SIZE(CfeMathOperator, 0x18);
void cfe_math_operator_dtor(CfeMathOperator* self);
void cfe_math_operator_destroy(CfeMathOperator* self);
void cfe_math_operator_load(CfeMathOperator* self, EvalLoadCtx* ctx, u32 arg);
u32 cfe_math_operator_serialize(CfeMathOperator* self, EvalBinWriter* w, void* helper);
// @gow1 004d9288 @gow2 00513f48
const EvalVt g_cfe_math_operator_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cfe_math_operator_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cfe_math_operator_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cfe_math_operator_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_two_0c_8_10),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_f4f1c8f0),
        reinterpret_cast<EvalSlot>(cfe_math_operator_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_float),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_two_1c_8_10),
        reinterpret_cast<EvalSlot>(cfe_math_operator_eval),
    },
    nullptr,
    nullptr,
    nullptr,
};
static void cfe_math_operator_load_op(CfeMathOperator* self, core::Reader* r) {
    be<u32> name;
    core::reader_read(r, &name, 4);
    switch (u32(name)) {
    case 0x7bb843f2: self->op = 0; break;
    case 0xce564c19: self->op = 1; break;
    case 0xfeb877db: self->op = 2; break;
    case 0x7eed5862: self->op = 3; break;
    case 0x11825a1c: self->op = 4; break;
    case 0x1bd4129c: self->op = 5; break;
    case 0x27d92dc5: self->op = 6; break;
    case 0x4bcab5e4: self->op = 7; break;
    case 0x219985c2: self->op = 8; break;
    case 0xae3161b3: self->op = 9; break;
    case 0xdbab357c: self->op = 10; break;
    case 0x50d68634: self->op = 11; break;
    case 0x2b7dba2e: self->op = 12; break;
    default: break;
    }
}
// @gow1 002aa250 @gow2 001caaa0 @gow1 002ba374 @gow2 001dabc4
void cfe_math_operator_dtor(CfeMathOperator* self) {
    self->vt = reinterpret_cast<const void*>(&g_cfe_math_operator_vt);
    release_eval(self->rhs);
    release_eval(self->lhs);
    self->vt = &g_eval_base_vt;
}
// @gow1 002aa1dc @gow2 001caa2c
void cfe_math_operator_destroy(CfeMathOperator* self) {
    cfe_math_operator_dtor(self);
    mem::free_checked(self);
}
// @gow1 002b738c @gow2 001d7bdc
void cfe_math_operator_load(CfeMathOperator* self, EvalLoadCtx* ctx, u32 arg) {
    static const char kUnknown[] =
        "Unknown property 0x%08x in evaluator loader CFEMathOperator_float.\n";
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
        if (u32(key) == 0xd3d99e8b) {
            bind_float_child(self->lhs, ctx, u16(size), arg);
        } else if (u32(key) == 0x4ad0cf31) {
            bind_float_child(self->rhs, ctx, u16(size), arg);
        } else if (u32(key) == 0x2ed0c5d7) {
            cfe_math_operator_load_op(self, r);
        } else {
            assets::debug_log(kUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}
// @gow1 002a22b4 @gow2 001c2b04
u32 cfe_math_operator_serialize(CfeMathOperator* self, EvalBinWriter* w, void* helper) {
    u32 start = eval_serialize_header(self, 0x18, w, helper);
    u8* img = w->buf.get() + start;
    if (EvalBase* child = self->lhs.px.get()) {
        eval_write_be_u32(img + 0x8, eval_serialize_child_tag(child, w, helper));
    }
    if (EvalBase* child = self->rhs.px.get()) {
        eval_write_be_u32(img + 0x10, eval_serialize_child_tag(child, w, helper));
    }
    return start + u32(w->base);
}

// CFESampleAndHold_float (vt 0x4d92b8)
struct CfeSampleAndHold {
    bep<const void> vt;
    SharedPtr<EvalBase> a;
    SharedPtr<EvalBase> b;
    SharedPtr<EvalBase> c;
    u8 _pad[8];
};
GOWC_SIZE(CfeSampleAndHold, 0x24);
void cfe_sample_and_hold_dtor(CfeSampleAndHold* self);
void cfe_sample_and_hold_destroy(CfeSampleAndHold* self);
void cfe_sample_and_hold_load(CfeSampleAndHold* self, EvalLoadCtx* ctx, u32 arg);
u32 cfe_sample_and_hold_serialize(CfeSampleAndHold* self, EvalBinWriter* w, void* helper);
// @gow1 004d92b8 @gow2 00513f78
const EvalVt g_cfe_sample_and_hold_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cfe_sample_and_hold_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cfe_sample_and_hold_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cfe_sample_and_hold_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_three_0c),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_db257918),
        reinterpret_cast<EvalSlot>(cfe_sample_and_hold_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_float),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_dual_stamp_write),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_sample_hold_evaluate),
    },
    nullptr,
    nullptr,
    nullptr,
};
// @gow1 002aa330 @gow2 001cab80 @gow1 002aa448 @gow2 001cac98
void cfe_sample_and_hold_dtor(CfeSampleAndHold* self) {
    self->vt = reinterpret_cast<const void*>(&g_cfe_sample_and_hold_vt);
    release_eval(self->c);
    release_eval(self->b);
    release_eval(self->a);
    self->vt = &g_eval_base_vt;
}
// @gow1 002aa2ac @gow2 001caafc
void cfe_sample_and_hold_destroy(CfeSampleAndHold* self) {
    cfe_sample_and_hold_dtor(self);
    mem::free_checked(self);
}
// @gow1 002b7884 @gow2 001d80d4
void cfe_sample_and_hold_load(CfeSampleAndHold* self, EvalLoadCtx* ctx, u32 arg) {
    static const char kUnknown[] =
        "Unknown property 0x%08x in evaluator loader CFESampleAndHold_float.\n";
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
        if (u32(key) == 0xf6a773f5) {
            bind_float_child(self->a, ctx, u16(size), arg);
        } else if (u32(key) == 0xbff8a239) {
            bind_float_child(self->b, ctx, u16(size), arg);
        } else if (u32(key) == 0x19e91dd3) {
            bind_float_child(self->c, ctx, u16(size), arg);
        } else {
            assets::debug_log(kUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}
// @gow1 002a2560 @gow2 001c2db0
u32 cfe_sample_and_hold_serialize(CfeSampleAndHold* self, EvalBinWriter* w, void* helper) {
    u32 start = eval_serialize_header(self, 0x24, w, helper);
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
    return start + u32(w->base);
}

// CFEPulse_float (vt 0x4d92e8)
struct CfePulse {
    bep<const void> vt;
    SharedPtr<EvalBase> a;           // +0x04  0x872c3851
    SharedPtr<EvalBase> b;           // +0x0c  0x074534e9
    SharedPtr<EvalBase> c;           // +0x14  0x09125c23
    SharedPtr<EvalBase> d;           // +0x1c  0xb9c01a9d
    u8 flag_24;                      // +0x24  0x016db2d0
    u8 _pad_25[3];
    SharedPtr<EvalBase> e;           // +0x28  0x19e91dd3
};
GOWC_SIZE(CfePulse, 0x30);
void cfe_pulse_dtor(CfePulse* self);
void cfe_pulse_destroy(CfePulse* self);
void cfe_pulse_load(CfePulse* self, EvalLoadCtx* ctx, u32 arg);
u32 cfe_pulse_serialize(CfePulse* self, EvalBinWriter* w, void* helper);
// @gow1 004d92e8 @gow2 00513fa8
const EvalVt g_cfe_pulse_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cfe_pulse_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cfe_pulse_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cfe_pulse_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_0c_4_c_14_1c_28),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_b000b63f),
        reinterpret_cast<EvalSlot>(cfe_pulse_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_float),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_1c_4_c_14_1c_28),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_select2_evaluate),
    },
    nullptr,
    nullptr,
    nullptr,
};
// Alternate/expanded SharedCount release twin of the primary dtor at 0x2bcbf4.
// @gow1 002b9878 @gow2 001da0c8 @gow1 002bcbf4 @gow2 001dd444
void cfe_pulse_dtor(CfePulse* self) {
    self->vt = reinterpret_cast<const void*>(&g_cfe_pulse_vt);
    release_eval(self->e);
    release_eval(self->d);
    release_eval(self->c);
    release_eval(self->b);
    release_eval(self->a);
    self->vt = &g_eval_base_vt;
}
// @gow1 002bb00c @gow2 001db85c
void cfe_pulse_destroy(CfePulse* self) {
    cfe_pulse_dtor(self);
    mem::free_checked(self);
}
// @gow1 002b7cdc @gow2 001d852c
void cfe_pulse_load(CfePulse* self, EvalLoadCtx* ctx, u32 arg) {
    static const char kUnknown[] =
        "Unknown property 0x%08x in evaluator loader CFEPulse_float.\n";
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
        if (u32(key) == 0x872c3851) {
            bind_float_child(self->a, ctx, u16(size), arg);
        } else if (u32(key) == 0x074534e9) {
            bind_float_child(self->b, ctx, u16(size), arg);
        } else if (u32(key) == 0x09125c23) {
            bind_float_child(self->c, ctx, u16(size), arg);
        } else if (u32(key) == 0xb9c01a9d) {
            bind_float_child(self->d, ctx, u16(size), arg);
        } else if (u32(key) == 0x19e91dd3) {
            bind_float_child(self->e, ctx, u16(size), arg);
        } else if (u32(key) == 0x016db2d0) {
            u8 b = 0;
            core::reader_read(r, &b, 1);
            self->flag_24 = static_cast<u8>(b != 0);
        } else {
            assets::debug_log(kUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}
// @gow1 002a28e0 @gow2 001c3130
u32 cfe_pulse_serialize(CfePulse* self, EvalBinWriter* w, void* helper) {
    u32 start = eval_serialize_header(self, 0x30, w, helper);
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
        eval_write_be_u32(img + 0x1c, eval_serialize_child_tag(child, w, helper));
    }
    if (EvalBase* child = self->e.px.get()) {
        eval_write_be_u32(img + 0x28, eval_serialize_child_tag(child, w, helper));
    }
    return start + u32(w->base);
}

}  // namespace gowc::fx
