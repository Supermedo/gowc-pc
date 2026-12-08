// SuperMedo God of War Collection PC - decompiled GOW1: the evaluator base vtable (0x4d9468).
// Every concrete evaluator destructor finishes by pointing at this table.
#include "gow1/fx/eval.h"
#include "gow1/mem/heap.h"
#include "sdk/cxxrt.h"

namespace gowc::fx {

// The base's own slots: the destructors only reset the vtable, slot 0x0c does nothing, slot 0x14 (the
// serializer) writes nothing and returns 0.
// The eight abstract family bases (float, bool, vector, color, pve motion / emit, kind 6, ude; vtables in
// eval_load.cpp) have their own copies of these two, byte for byte the same (they too point at 0x4d9468).
// @gow1 00408580 @gow2 003e37a0 @gow1 00409f94 @gow1 0040a00c @gow1 00409fd0 @gow1 00409f1c @gow2 003e5290 @gow2 003e52cc @gow2 003e5308 @gow2 003e5344 @gow2 003e5380 @gow2 003e53bc @gow2 003e53f8 @gow2 003e5254 @gow1 0040a0c0 @gow1 0040a084
// @gow1 0040a048 @gow1 00409f58
void eval_base_dtor(EvalBase* self) { self->vt = &g_eval_base_vt; }
// @gow1 00408550 @gow2 003e3770 @gow1 00409f64 @gow1 00409fdc @gow1 00409fa0 @gow1 0040a0cc @gow1 0040a090 @gow1 0040a054
// @gow1 0040a018 @gow1 00409f28 @gow2 003e529c @gow2 003e52d8 @gow2 003e5314 @gow2 003e5350 @gow2 003e538c @gow2 003e53c8 @gow2 003e5404 @gow2 003e5260
void eval_base_destroy(EvalBase* self) {
    self->vt = &g_eval_base_vt;
    mem::free_checked(self);
}
// @gow1 0040852c @gow2 003e373c
void eval_base_nop(EvalBase*, ...) {}
// @gow1 00408530 @gow2 003e3758 @gow2 003e3760 @gow2 003e3768 @gow2 003e3740 @gow2 003e3748 @gow2 003e3750 @gow1 00408538  (0x408538, an identical copy, is the cmpve_* vtables' slot)
u32 eval_base_ret0(EvalBase*, ...) { return 0; }

// @gow1 004d9468 @gow2 00514148
const EvalBaseVt g_eval_base_vt = {
    eval_base_dtor,
    eval_base_destroy,
    reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(sdk::pure_virtual_called),
    eval_base_nop,
    reinterpret_cast<void (*)(EvalBase*, ...)>(sdk::pure_virtual_called),
    reinterpret_cast<void (*)(EvalBase*, ...)>(eval_base_ret0),
    reinterpret_cast<void (*)(EvalBase*, ...)>(sdk::pure_virtual_called),
    reinterpret_cast<void (*)(EvalBase*, ...)>(sdk::pure_virtual_called),
    reinterpret_cast<void (*)(EvalBase*, ...)>(sdk::pure_virtual_called),
};

}  // namespace gowc::fx
