// SuperMedo God of War Collection PC - decompiled GOW1: helpers for evaluator property loaders.
#include "sdk/cxxrt.h"
#include "gow1/fx/eval.h"

#include <cstring>

#include "gow1/core/reader.h"
#include "gow1/mem/heap.h"

namespace gowc::fx {

// vt+0x18 "init range" out-block written by the float/vector/color families.
struct EvalRangeOut {
    be<f32> lo;    // +0x00  ~FLT_MIN (0x00800000)
    be<f32> hi;    // +0x04  FLT_MAX
    be<u32> kind;  // +0x08
    u8 flag;       // +0x0c
    u8 _0d[3];
};
GOWC_SIZE(EvalRangeOut, 0x10);

namespace {

constexpr u32 kRangeLoBits = 0x00800000u;
constexpr u32 kRangeHiBits = 0x7f7fffffu;

void write_range_out(EvalRangeOut* out, u32 kind) {
    u32 lo = kRangeLoBits;
    u32 hi = kRangeHiBits;
    std::memcpy(&out->lo, &lo, 4);
    std::memcpy(&out->hi, &hi, 4);
    out->kind = kind;
    out->flag = 0;
}

}  // namespace

EvalBase* factory_create_child(EvalLoadCtx* ctx, u32 vt_byte_off, u32 hash, u16 size, u32 arg) {
    void* fac = ctx->factories.get();
    const void* vt = *reinterpret_cast<bep<const void>*>(fac);
    auto* slot = reinterpret_cast<const void* const*>(vt)[vt_byte_off / 4];
    using CreateFn = EvalBase* (*)(void*, u32, u32, void*, u32);
    return reinterpret_cast<CreateFn>(const_cast<void*>(slot))(fac, hash, size, ctx->reader.get(), arg);
}

// When EvalLoadCtx::flags bit0 is set, property loaders reuse an existing child: read the payload
// type-hash, compare against slot_10(self), and either call load() or skip the remaining bytes.
// @gow1 002bdb14 @gow2 001de364
s32 eval_load_child(EvalBase* child, EvalLoadCtx* ctx, u16 size, u32 arg) {
    auto* r = static_cast<core::Reader*>(ctx->reader.get());
    be<u32> hash{};
    core::reader_read(r, &hash, 4);
    const u32 remain = u32(u16(size)) - 4u;
    if (!child) {
        core::reader_read(r, nullptr, remain);
        return 0;
    }
    using TypeFn = u32 (*)(EvalBase*);
    const u32 got = reinterpret_cast<TypeFn>(child->vt->slot_10)(child);
    if (got != u32(hash)) {
        core::reader_read(r, nullptr, remain);
        return 0;
    }
    child->vt->load(child, ctx, arg);
    return 1;
}

// Float-family vt+0x18: write default numeric range into the caller out-block.
// @gow1 002bdc9c @gow2 001de4ec
void eval_range_float(EvalBase* /*self*/, EvalRangeOut* out) { write_range_out(out, 0); }
// @gow1 002bdce8 @gow2 001de538
void eval_range_ude(EvalBase* /*self*/, EvalRangeOut* out) { write_range_out(out, 7); }
// @gow1 002bdd34 @gow2 001de584
void eval_range_6(EvalBase* /*self*/, EvalRangeOut* out) { write_range_out(out, 6); }
// @gow1 002bdd80 @gow2 001de5d0
void eval_range_pve_emit(EvalBase* /*self*/, EvalRangeOut* out) { write_range_out(out, 5); }
// @gow1 002bddcc @gow2 001de61c
void eval_range_pve_motion(EvalBase* /*self*/, EvalRangeOut* out) { write_range_out(out, 4); }
// @gow1 002bde18 @gow2 001de668
void eval_range_color(EvalBase* /*self*/, EvalRangeOut* out) { write_range_out(out, 3); }
// @gow1 002bde64 @gow2 001de6b4
void eval_range_vector(EvalBase* /*self*/, EvalRangeOut* out) { write_range_out(out, 2); }
// @gow1 002bdeb0 @gow2 001de700
void eval_range_bool(EvalBase* /*self*/, EvalRangeOut* out) { write_range_out(out, 1); }

// In-place range init used by a few non-vt helpers (writes onto `self`).
struct EvalRangeSelf {
    be<f32> lo;
    be<f32> hi;
    be<u32> kind;
    be<u32> flags;
};
GOWC_SIZE(EvalRangeSelf, 0x10);

// @gow1 002bda50 @gow2 001de2a0 @gow1 002bda78 @gow2 001de2c8
void eval_range_self_init(EvalRangeSelf* self) {
    u32 lo = kRangeLoBits;
    u32 hi = kRangeHiBits;
    std::memcpy(&self->lo, &lo, 4);
    std::memcpy(&self->hi, &hi, 4);
    self->kind = 9;
    self->flags = u32(self->flags) & 0x7fffffffu;
}

// Empty stubs (vt slots that just return).
// @gow1 002bdaa0 @gow2 001de2f0
void eval_nop_2bdaa0() {}
// @gow1 002bdaa4 @gow2 001de2f4
void eval_nop_2bdaa4() {}

// Derived buffer object (vt 0x4d94d0) that falls back to base vt 0x4d9668 after releasing +0x10.
struct EvalBufObj {
    bep<const void> vt;   // +0x00
    be<u32> rem;          // +0x04
    be<u32> pos;          // +0x08
    be<u32> cap;          // +0x0c
    bep<void> buf;        // +0x10
};

s32 eval_buf_advance(EvalBufObj* self, s32 n);
void eval_buf_destruct(EvalBufObj* self);
void eval_buf_destroy(EvalBufObj* self);
extern const void* const g_eval_buf_base_vt[];

// @gow1 00409ed0 @gow2 003e5208  slot 0x0c: the address `offset` bytes into the buffer (cap + offset)
u8* eval_buf_at(EvalBufObj* self, u32 offset) { return ptr<u8>(u32(self->cap) + offset); }

// the base class destructors (vtable 0x4d9668)
// @gow1 00409f10 @gow2 003e5248
void eval_buf_base_destruct(EvalBufObj* self) { self->vt = reinterpret_cast<const void*>(g_eval_buf_base_vt); }
// @gow1 00409ee0 @gow2 003e5218
void eval_buf_base_destroy(EvalBufObj* self) {
    self->vt = reinterpret_cast<const void*>(g_eval_buf_base_vt);
    mem::free_checked(self);
}

// @gow1 004d94d0 @gow2 005141d0
const void* const g_eval_buf_vt[] = {
    reinterpret_cast<const void*>(eval_buf_destruct),
    reinterpret_cast<const void*>(eval_buf_destroy),
    reinterpret_cast<const void*>(eval_buf_advance),
    reinterpret_cast<const void*>(eval_buf_at),
};
// @gow1 004d9668 @gow2 00514368 - the base: dtor, deleting dtor, two pure virtuals.
const void* const g_eval_buf_base_vt[] = {
    reinterpret_cast<const void*>(eval_buf_base_destruct),
    reinterpret_cast<const void*>(eval_buf_base_destroy),
    reinterpret_cast<const void*>(sdk::pure_virtual_called),
    reinterpret_cast<const void*>(sdk::pure_virtual_called),
};

// @gow1 002bdaa8 @gow2 001de2f8
s32 eval_buf_advance(EvalBufObj* self, s32 n) {
    const s32 used = s32(u32(self->pos)) - s32(u32(self->cap));
    self->rem = u32(self->rem) - u32(n);
    self->pos = u32(self->pos) + u32(n);
    return used;
}

// @gow1 002bdad0 @gow2 001de320 @gow1 002bdefc @gow2 001de74c
void eval_buf_destruct(EvalBufObj* self) {
    self->vt = reinterpret_cast<const void*>(g_eval_buf_vt);
    mem::free_checked(self->buf.get());
    self->buf = nullptr;
    self->vt = reinterpret_cast<const void*>(g_eval_buf_base_vt);
}

// @gow1 002bdf40 @gow2 001de790
void eval_buf_destroy(EvalBufObj* self) {
    eval_buf_destruct(self);
    mem::free_checked(self);
}

// The abstract family bases: dtor, deleting dtor, pure load, nop 0x0c, pure 0x10, serializer 0x14 (writes
// nothing, 0), the family's range writer at 0x18, then pure slots (pve motion's last one is the 0-returning
// copy 0x408538). Nothing constructs them directly; derived destructors go straight to 0x4d9468.
#define GOWC_PV reinterpret_cast<const void*>(sdk::pure_virtual_called)
#define GOWC_FAMILY_HEAD(range)                                                                  reinterpret_cast<const void*>(eval_base_dtor), reinterpret_cast<const void*>(eval_base_destroy), GOWC_PV,         reinterpret_cast<const void*>(eval_base_nop), GOWC_PV, reinterpret_cast<const void*>(eval_base_ret0),         reinterpret_cast<const void*>(range)
// @gow1 004d94e8
const void* const g_eval_ude_base_vt[] = {GOWC_FAMILY_HEAD(eval_range_ude), GOWC_PV, GOWC_PV, GOWC_PV, GOWC_PV};
// @gow1 004d9520
const void* const g_eval_kind6_base_vt[] = {GOWC_FAMILY_HEAD(eval_range_6), GOWC_PV};
// @gow1 004d9548
const void* const g_eval_pve_emit_base_vt[] = {GOWC_FAMILY_HEAD(eval_range_pve_emit), GOWC_PV, GOWC_PV};
// @gow1 004d9578
const void* const g_eval_pve_motion_base_vt[] = {GOWC_FAMILY_HEAD(eval_range_pve_motion), GOWC_PV, GOWC_PV,
                                                 reinterpret_cast<const void*>(eval_base_ret0)};
// @gow1 004d95a8
const void* const g_eval_color_base_vt[] = {GOWC_FAMILY_HEAD(eval_range_color), GOWC_PV, GOWC_PV};
// @gow1 004d95d8
const void* const g_eval_vector_base_vt[] = {GOWC_FAMILY_HEAD(eval_range_vector), GOWC_PV, GOWC_PV};
// @gow1 004d9608
const void* const g_eval_bool_base_vt[] = {GOWC_FAMILY_HEAD(eval_range_bool), GOWC_PV, GOWC_PV};
// @gow1 004d9638
const void* const g_eval_float_base_vt[] = {GOWC_FAMILY_HEAD(eval_range_float), GOWC_PV, GOWC_PV};
#undef GOWC_FAMILY_HEAD
#undef GOWC_PV

}  // namespace gowc::fx
