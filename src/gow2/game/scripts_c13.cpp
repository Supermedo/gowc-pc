// SuperMedo God of War Collection PC - decompiled GOW2: small script first-runs. Checked against
// the asm.
#include "gowc/types.h"
#include "gow1/engine/c4_object.h"
#include "gow1/mem/heap.h"

namespace gowc::foe {
void ares_sky_set(void* st);   // 0xe1504 (scr_ares_sky.cpp)
}

namespace gowc::game {
void scr_state_free2(u8* o);   // 0x3a6b60 (script_objects2.cpp)
void slot_nop_c6(void*);       // 0x3a6b5c (vslots_c6.cpp)

namespace {
template <class T> T& fld(u8* o, u32 off) { return *reinterpret_cast<T*>(o + off); }
// the object runs: active (+4 bit 2) and its owner (+0x18) none or not hidden (bit 0)
bool runs(u8* o) {
    if (!(u16(fld<be<u16>>(o, 4)) & 4)) return false;
    const u32 owner = fld<be<u32>>(o, 0x18);
    return owner == 0 || !(u16(*ptr<be<u16>>(owner + 4)) & 1);
}
}  // namespace

// @gow2 003a6b9c  (GOW1 scr_sky_first_run 0x357fac's shape) a one-byte state made once and kept as the current Ares sky
// state (0xe1504), freed by the release (+0x48); running, its run (+0x3c) does nothing
void scr_sky_state_first_run_c13(engine::C4Obj* obj) {
    u8* o = reinterpret_cast<u8*>(obj);
    if (u32(fld<be<u32>>(o, 0x50)) == 0) {
        void* st = mem::alloc(1);
        foe::ares_sky_set(st);
        fld<be<u32>>(o, 0x50) = addr_of(st);
    }
    fld<bfn<void(u8*)>>(o, 0x48) = scr_state_free2;
    if (!runs(o)) return;
    fld<bfn<void(void*)>>(o, 0x3c) = slot_nop_c6;
}

}  // namespace gowc::game
