// SuperMedo God of War Collection PC - decompiled GOW1: CVECircleTangent / CVECircle_vector.
#include "gow1/fx/eval.h"
#include "gow1/assets/asset_path.h"
#include "gow1/fx/eval_run.h"
#include "gow1/fx/sound_params.h"
#include "gow1/fx/fx_vtables.h"

#include "gow1/core/reader.h"
#include "gow1/mem/heap.h"

namespace gowc::fx {


struct CveCircleTangent {
    bep<const void> vt;              // +0x00
    SharedPtr<EvalBase> a;           // +0x04  0xc1406a0d float
    SharedPtr<EvalBase> b;           // +0x0c  0x3cd06b6c float
    SharedPtr<EvalBase> c;           // +0x14  0x102a2ef0 vector
    SharedPtr<EvalBase> d;           // +0x1c  0x475cee12 vector
};
GOWC_OFFSET(CveCircleTangent, a, 0x04);
GOWC_OFFSET(CveCircleTangent, d, 0x1c);
GOWC_SIZE(CveCircleTangent, 0x24);

struct CveCircle {
    bep<const void> vt;              // +0x00
    SharedPtr<EvalBase> a;           // +0x04  0xc1406a0d float
    SharedPtr<EvalBase> b;           // +0x0c  0x3cd06b6c float
    SharedPtr<EvalBase> c;           // +0x14  0x102a2ef0 vector
    SharedPtr<EvalBase> d;           // +0x1c  0x475cee12 vector
};
GOWC_OFFSET(CveCircle, a, 0x04);
GOWC_OFFSET(CveCircle, d, 0x1c);
GOWC_SIZE(CveCircle, 0x24);

void cve_circle_tangent_dtor(CveCircleTangent* self);
void cve_circle_tangent_destroy(CveCircleTangent* self);
void cve_circle_dtor(CveCircle* self);
void cve_circle_destroy(CveCircle* self);
void cve_circle_tangent_load(CveCircleTangent* self, EvalLoadCtx* ctx, u32 arg);
void cve_circle_load(CveCircle* self, EvalLoadCtx* ctx, u32 arg);
u32 cve_circle_tangent_serialize(CveCircleTangent* self, EvalBinWriter* w, void* helper);
u32 cve_circle_serialize(CveCircle* self, EvalBinWriter* w, void* helper);

// @gow1 004d8dd8 @gow2 00513a98
const EvalVt g_cve_circle_tangent_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cve_circle_tangent_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cve_circle_tangent_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cve_circle_tangent_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_four_0c),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_825826e8),
        reinterpret_cast<EvalSlot>(cve_circle_tangent_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_vector),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_four_1c),
        reinterpret_cast<EvalSlot>(cve_circle_tangent_eval),
    },
    nullptr,
    nullptr,
    nullptr,
};

// @gow1 004d8e08 @gow2 00513ac8
const EvalVt g_cve_circle_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cve_circle_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cve_circle_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cve_circle_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_four_0c),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_7b3b15f6),
        reinterpret_cast<EvalSlot>(cve_circle_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_vector),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_four_1c),
        reinterpret_cast<EvalSlot>(cve_circle_eval),
    },
    nullptr,
    nullptr,
    nullptr,
};

static const char kUnknownTangent[] =
    "Unknown property 0x%08x in evaluator loader CVECircleTangent_vector.\n";
static const char kUnknownCircle[] =
    "Unknown property 0x%08x in evaluator loader CVECircle_vector.\n";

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

template <typename T>
static void load_circle_like(T* self, EvalLoadCtx* ctx, u32 arg, const char* unknown) {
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
        if (u32(key) == 0xc1406a0d) {
            bind_float_child(self->a, ctx, u16(size), arg);
        } else if (u32(key) == 0x3cd06b6c) {
            bind_float_child(self->b, ctx, u16(size), arg);
        } else if (u32(key) == 0x102a2ef0) {
            bind_vector_child(self->c, ctx, u16(size), arg);
        } else if (u32(key) == 0x475cee12) {
            bind_vector_child(self->d, ctx, u16(size), arg);
        } else {
            assets::debug_log(unknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}

// Alternate/expanded SharedCount release twin of the primary dtor at 0x2bbf18.
// @gow1 002b8e68 @gow2 001d96b8 @gow1 002bbf18 @gow2 001dc768
void cve_circle_tangent_dtor(CveCircleTangent* self) {
    self->vt = reinterpret_cast<const void*>(&g_cve_circle_tangent_vt);
    release_eval(self->d);
    release_eval(self->c);
    release_eval(self->b);
    release_eval(self->a);
    self->vt = &g_eval_base_vt;
}

// @gow1 002bc8e4 @gow2 001dd134
void cve_circle_tangent_destroy(CveCircleTangent* self) {
    cve_circle_tangent_dtor(self);
    mem::free_checked(self);
}

// @gow1 002b2b2c @gow2 001d337c
void cve_circle_tangent_load(CveCircleTangent* self, EvalLoadCtx* ctx, u32 arg) {
    load_circle_like(self, ctx, arg, kUnknownTangent);
}

// @gow1 002b9a54 @gow2 001da2a4 @gow1 002bc4d8 @gow2 001dcd28
void cve_circle_dtor(CveCircle* self) {
    self->vt = reinterpret_cast<const void*>(&g_cve_circle_vt);
    release_eval(self->d);
    release_eval(self->c);
    release_eval(self->b);
    release_eval(self->a);
    self->vt = &g_eval_base_vt;
}

// @gow1 002bb5a4 @gow2 001dbdf4
void cve_circle_destroy(CveCircle* self) {
    cve_circle_dtor(self);
    mem::free_checked(self);
}

// @gow1 002b306c @gow2 001d38bc
void cve_circle_load(CveCircle* self, EvalLoadCtx* ctx, u32 arg) {
    load_circle_like(self, ctx, arg, kUnknownCircle);
}

// @gow1 0029e408 @gow2 001bec58
u32 cve_circle_tangent_serialize(CveCircleTangent* self, EvalBinWriter* w, void* helper) {
    u32 start = eval_serialize_header(self, 0x24, w, helper);
    u8* img = w->buf.get() + start;
    SharedPtr<EvalBase>* slots[] = {&self->a, &self->b, &self->c, &self->d};
    static const u32 kOff[] = {4, 0xc, 0x14, 0x1c};
    for (int i = 0; i < 4; ++i) {
        if (EvalBase* child = slots[i]->px.get()) {
            eval_write_be_u32(img + kOff[i], eval_serialize_child_tag(child, w, helper));
        }
    }
    return start + u32(w->base);
}

// @gow1 0029e7f8 @gow2 001bf048
u32 cve_circle_serialize(CveCircle* self, EvalBinWriter* w, void* helper) {
    u32 start = eval_serialize_header(self, 0x24, w, helper);
    u8* img = w->buf.get() + start;
    SharedPtr<EvalBase>* slots[] = {&self->a, &self->b, &self->c, &self->d};
    static const u32 kOff[] = {4, 0xc, 0x14, 0x1c};
    for (int i = 0; i < 4; ++i) {
        if (EvalBase* child = slots[i]->px.get()) {
            eval_write_be_u32(img + kOff[i], eval_serialize_child_tag(child, w, helper));
        }
    }
    return start + u32(w->base);
}

}  // namespace gowc::fx
