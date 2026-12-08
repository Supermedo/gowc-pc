// SuperMedo God of War Collection PC - decompiled GOW1: CEPVEAngleSphere_emitterPV (vt 0x4d89b8).
// Particle-velocity evaluator: random direction inside a yaw/pitch cone, optional euler orientation,
// two speed scales into a pair of output vectors, optional offset (world or oriented).
#include "gow1/fx/eval.h"
#include "gow1/assets/asset_path.h"
#include "gow1/fx/sound_params.h"
#include "gow1/fx/fx_vtables.h"

#include "gow1/core/reader.h"
#include "gow1/core/trig.h"
#include "gow1/mem/heap.h"

namespace gowc::component {
be<f32>* random_cone_dir(be<f32>* out, be<u32>* seed, f32 span_y, f32 span_z);   // 0x2ea8d4 (perlin.cpp)
}

namespace gowc::fx {


struct CepveAngleSphere;
void cepve_angle_sphere_evaluate(CepveAngleSphere* self, EvalCtx* ctx, f32* out_a, f32* out_b);
void cepve_angle_sphere_dtor(CepveAngleSphere* self);
void cepve_angle_sphere_destroy(CepveAngleSphere* self);
void cepve_angle_sphere_load(CepveAngleSphere* self, EvalLoadCtx* ctx, u32 arg);
u32 cepve_angle_sphere_serialize(CepveAngleSphere* self, EvalBinWriter* w, void* helper);

static constexpr f32 kDegToRad = 0.017453292f;   // TOC constant 0x503248 (0x3c8efa35)
static constexpr f32 kZero = 0.0f;               // TOC constant 0x503108

}  // namespace gowc::fx

extern "C" gowc::be<gowc::f32> g_00562688[12];   // the identity 3x4 matrix (boot/data_static_init.cpp)

namespace gowc::fx {

struct CepveAngleSphere {
    bep<const void> vt;                       // +0x00
    SharedPtr<FloatEval> speed_a;             // +0x04  0x3cd06b6c
    SharedPtr<FloatEval> speed_b;             // +0x0c  0x47aeb4ff
    SharedPtr<FloatEval> angle_a;             // +0x14  0x55ffc93d
    SharedPtr<FloatEval> angle_b;             // +0x1c  0x59abd40c
    SharedPtr<VectorEval> euler;              // +0x24  0xfd3d5fa2
    u8 orient_offset;                         // +0x2c  0x04e3bb04
    u8 _2d[3];
    SharedPtr<VectorEval> offset;             // +0x30  0x73523e97
};
GOWC_OFFSET(CepveAngleSphere, orient_offset, 0x2c);
GOWC_SIZE(CepveAngleSphere, 0x38);

// @gow1 004d89b8 @gow2 00513678
const EvalVt g_cepve_angle_sphere_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cepve_angle_sphere_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cepve_angle_sphere_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cepve_angle_sphere_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_0c_4_c_14_1c_24_30),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_179b6e78),
        reinterpret_cast<EvalSlot>(cepve_angle_sphere_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_pve_emit),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_1c_4_c_14_1c_24_30),
        reinterpret_cast<EvalSlot>(cepve_angle_sphere_evaluate),
    },
    nullptr,
    nullptr,
    nullptr,
};

static const char kAngleSphereUnknown[] =
    "Unknown property 0x%08x in evaluator loader CEPVEAngleSphere_emitterPV.\n";

static void bind_float_child(SharedPtr<FloatEval>& slot, EvalLoadCtx* ctx, u16 size, u32 arg) {
    if (u32(ctx->flags) & 1) {
        return;
    }
    be<u32> child_hash;
    core::reader_read(static_cast<core::Reader*>(ctx->reader.get()), &child_hash, 4);
    auto* child = static_cast<FloatEval*>(factory_create_child(ctx, 8, u32(child_hash), size, arg));
    bind_shared_child(slot, child, &g_eval_shared_float_vt);
}

static void bind_vector_child(SharedPtr<VectorEval>& slot, EvalLoadCtx* ctx, u16 size, u32 arg) {
    if (u32(ctx->flags) & 1) {
        return;
    }
    be<u32> child_hash;
    core::reader_read(static_cast<core::Reader*>(ctx->reader.get()), &child_hash, 4);
    auto* child = static_cast<VectorEval*>(factory_create_child(ctx, 0x10, u32(child_hash), size, arg));
    bind_shared_child(slot, child, &g_eval_shared_vector_vt);
}

// @gow1 002abcb8 @gow2 001cc508
void cepve_angle_sphere_load(CepveAngleSphere* self, EvalLoadCtx* ctx, u32 arg) {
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
        if (u32(key) == 0x3cd06b6c) {
            bind_float_child(self->speed_a, ctx, u16(size), arg);
        } else if (u32(key) == 0x47aeb4ff) {
            bind_float_child(self->speed_b, ctx, u16(size), arg);
        } else if (u32(key) == 0x55ffc93d) {
            bind_float_child(self->angle_a, ctx, u16(size), arg);
        } else if (u32(key) == 0x59abd40c) {
            bind_float_child(self->angle_b, ctx, u16(size), arg);
        } else if (u32(key) == 0xfd3d5fa2) {
            bind_vector_child(self->euler, ctx, u16(size), arg);
        } else if (u32(key) == 0x73523e97) {
            bind_vector_child(self->offset, ctx, u16(size), arg);
        } else if (u32(key) == 0x04e3bb04) {
            u8 b = 0;
            core::reader_read(r, &b, 1);
            self->orient_offset = b != 0 ? 1 : 0;
        } else {
            assets::debug_log(kAngleSphereUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}

// @gow1 0029324c @gow2 001b3a9c @gow1 0028ec28 @gow2 001af478
void cepve_angle_sphere_dtor(CepveAngleSphere* self) {
    self->vt = reinterpret_cast<const void*>(&g_cepve_angle_sphere_vt);
    release_eval(self->offset);
    release_eval(self->euler);
    release_eval(self->angle_b);
    release_eval(self->angle_a);
    release_eval(self->speed_b);
    release_eval(self->speed_a);
    self->vt = &g_eval_base_vt;
}

// @gow1 0028c2b8 @gow2 001acb08
void cepve_angle_sphere_destroy(CepveAngleSphere* self) {
    cepve_angle_sphere_dtor(self);
    mem::free_checked(self);
}

// @gow1 00299d48 @gow2 001ba598
u32 cepve_angle_sphere_serialize(CepveAngleSphere* self, EvalBinWriter* w, void* helper) {
    u32 start = eval_serialize_header(self, 0x38, w, helper);
    u8* img = w->buf.get() + start;
    if (EvalBase* child = self->speed_a.px.get()) {
        eval_write_be_u32(img + 4, eval_serialize_child_tag(child, w, helper));
    }
    if (EvalBase* child = self->speed_b.px.get()) {
        eval_write_be_u32(img + 0xc, eval_serialize_child_tag(child, w, helper));
    }
    if (EvalBase* child = self->angle_a.px.get()) {
        eval_write_be_u32(img + 0x14, eval_serialize_child_tag(child, w, helper));
    }
    if (EvalBase* child = self->angle_b.px.get()) {
        eval_write_be_u32(img + 0x1c, eval_serialize_child_tag(child, w, helper));
    }
    if (EvalBase* child = self->euler.px.get()) {
        eval_write_be_u32(img + 0x24, eval_serialize_child_tag(child, w, helper));
    }
    if (EvalBase* child = self->offset.px.get()) {
        eval_write_be_u32(img + 0x30, eval_serialize_child_tag(child, w, helper));
    }
    return start + u32(w->base);
}

static void eval_vec(f32* out, VectorEval* e, EvalCtx* ctx) { eval_vector(out, e, ctx); }

// @gow1 00286a70 @gow2 001a72c0
void cepve_angle_sphere_evaluate(CepveAngleSphere* self, EvalCtx* ctx, f32* out_a, f32* out_b) {
    const f32 deg2rad = kDegToRad;
    const f32 z0 = kZero;

    f32 cone_a = eval_float(self->angle_a.px.get(), ctx);
    f32 cone_b = eval_float(self->angle_b.px.get(), ctx);

    be<f32> dir_be[3];
    component::random_cone_dir(dir_be, reinterpret_cast<be<u32>*>(ctx->rng.get()), cone_b * deg2rad,
                               cone_a * deg2rad);
    f32 dir[3] = {dir_be[0], dir_be[1], dir_be[2]};

    // scratch 3×4 - the PS3 loads these into NV regs before the euler branch; the oriented-offset
    // path still uses those register names, so seed the offset-basis from the same slots.
    const be<f32>* S = g_00562688;
    f32 dx = dir[0], dy = dir[1], dz = dir[2];

    // offset-basis registers as the prologue leaves them (f14,f23,f19 / f28,f0,f27 / f24,f31,f29 / f26,f21,f20)
    f32 b14 = S[5], b23 = S[3], b19 = S[4];
    f32 b28 = S[2], b00 = S[0], b27 = S[1];
    f32 b24 = S[8], b31 = S[6], b29 = S[7];
    f32 b26 = S[11], b21 = S[9], b20 = S[10];

    if (VectorEval* eu = self->euler.px.get()) {
        f32 eul[3];
        eval_vec(eul, eu, ctx);

        f32 az = eul[2] * deg2rad;
        f32 sz = math::sin_cos(az, 0);
        f32 cz = math::sin_cos(az, 1);
        f32 nsz = -sz;

        f32 ay = eul[1] * deg2rad;
        f32 sy = math::sin_cos(ay, 0);
        f32 cy = math::sin_cos(ay, 1);

        f32 t19 = cy * z0;
        f32 t20 = sz * z0;
        f32 t21 = nsz * z0;
        f32 t24 = (nsz + t19) + z0;

        f32 ax = eul[0] * deg2rad;
        f32 sx = math::sin_cos(ax, 0);
        f32 cx = math::sin_cos(ax, 1);

        f32 f12 = cz * sy + t21;
        f32 f18 = sz * sy + t19;
        f32 f25 = cz + t20;
        f32 f27 = sz * cx + t19;
        f32 f28 = cz * cx + t21;
        f32 f31 = sy * z0;
        f32 f13 = (-sy) * z0;
        f32 f29 = sy * z0 + z0;
        f32 f0 = f31 + z0;
        f32 f20 = t19 + t20;
        f18 = f31 + f18;
        f31 = f31 + f12;
        f25 = f25 + z0;
        f32 f21 = t21 + t19;
        f28 = f28 + f13;
        f27 = f13 + f27;
        f32 f22 = cx + f29;
        f32 f26 = (-sy) + f0;

        f20 = f20 + z0;
        f21 = f21 + z0;

        f32 u0 = f28 * z0;
        f32 u13 = f27 * z0;
        f32 u10 = f26 * z0;
        f32 u9 = t24 * z0;
        f32 u7 = f25 * z0;
        f32 u6 = f31 * z0;
        f32 nsx = -sx;
        f32 u5 = f18 * z0;
        f32 u8 = f22 * z0;
        f26 = f26 + z0;

        f32 v12 = t24 * cx + u0;
        f32 v4 = f25 * cx + u13;
        f32 v3 = cx * z0 + u10;
        f28 = f28 + u9;
        f27 = f27 + u7;
        u9 = u9 + u0;
        f32 w24 = t24 * nsx + u0;
        f32 w25 = f25 * nsx + u13;
        f32 w11 = nsx * z0 + u10;
        u7 = u7 + u13;
        f32 x23 = f31 * sx + v12;
        f32 x19 = f18 * sx + v4;
        f32 x14 = f22 * sx + v3;
        f28 = f28 + u6;
        f27 = f27 + u5;
        u10 = u10 + z0;
        f31 = f31 * cx + w24;
        f29 = f18 * cx + w25;
        f32 x24 = f22 * cx + w11;
        f32 x6 = u6 + u9;
        f32 x5 = u5 + u7;
        f32 x8 = u8 + u10;

        f32 p0 = dy * x23;
        f32 p12 = dy * x19;
        f32 p13 = dy * x14;
        f32 saved28 = f28;
        f32 f28b = f26 + u8;
        f21 = f21 + z0;
        f20 = f20 + z0;
        p0 = dx * saved28 + p0;
        p12 = dx * f27 + p12;
        p13 = dx * f28b + p13;
        f21 = f21 + x6;
        f32 f26b = x8 + z0;
        f20 = f20 + x5;
        p0 = dz * f31 + p0;
        p12 = dz * f29 + p12;
        p13 = dz * x24 + p13;
        dx = f21 + p0;
        dy = f20 + p12;
        dz = f26b + p13;

        // NV regs the oriented-offset path will read after the speed calls
        b14 = x14;
        b23 = x23;
        b19 = x19;
        b28 = saved28;
        b00 = saved28;
        b27 = f27;
        b24 = x24;
        b31 = f31;
        b29 = f29;
        b26 = f26b;
        b21 = f21;
        b20 = f20;
    }

    f32 scale_b = eval_float(self->speed_b.px.get(), ctx);
    out_b[0] = scale_b * dx;
    out_b[2] = scale_b * dz;
    out_b[1] = scale_b * dy;

    f32 scale_a = eval_float(self->speed_a.px.get(), ctx);
    out_a[0] = scale_a * dx;
    out_a[2] = scale_a * dz;
    out_a[1] = scale_a * dy;

    VectorEval* off = self->offset.px.get();
    if (!off) return;

    if (!self->orient_offset) {
        f32 o[3];
        eval_vec(o, off, ctx);
        out_a[0] += o[0];
        out_a[1] += o[1];
        out_a[2] += o[2];
        return;
    }

    f32 o[3];
    eval_vec(o, off, ctx);
    f32 ox = o[0], oy = o[1], oz = o[2];
    f32 a = oy * b14;
    f32 b = oy * b23;
    f32 c = oy * b19;
    a = ox * b28 + a;
    b = ox * b00 + b;
    c = ox * b27 + c;
    a = oz * b24 + a;
    b = oz * b31 + b;
    c = oz * b29 + c;
    a = a + b26;
    b = b + b21;
    c = c + b20;
    out_a[2] += a;
    out_a[0] += b;
    out_a[1] += c;
}

}  // namespace gowc::fx
