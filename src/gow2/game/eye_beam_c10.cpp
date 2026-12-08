// SuperMedo God of War Collection PC - decompiled GOW2: SCR_EyeBeam's script object and the Medusa script state's
// pool. Each checked against the asm.
//
// The Medusa block g_0058db78: +0xc the dyna descriptor of the scripts' states. A state: +4 its effect's handle.
#include "gowc/types.h"
#include "gow1/engine/c4_object.h"
#include "gow1/engine/object.h"
#include "engine/mem/heap.h"

extern "C" {
extern gowc::be<gowc::u32> g_00577518;   // the object handle table
extern gowc::be<gowc::u32> g_007eec6c;   // the script object being run (c4_level2.cpp)
extern gowc::u8 g_0058db78[0x28];        // the Medusa magic's state
}

namespace gowc::engine {
mem::Pool* dyna_pool_find(u8* desc, mem::Heap* heap);   // 0x2abbb8 (dyna_pool.cpp)
ObjClass* c4_obj_parent_level(ObjHdr* o);              // 0x24eed8 (instance_level.cpp)
}  // namespace gowc::engine

namespace gowc::game {
void medusa_state_init_c11(u8* st, u8* c, u8* rec);   // 0x119738 (medusa_c11.cpp)
u8* move_cmd_find_like2(u8* hv, u8* o, u32 flags);   // 0xe4800 (play_fx2.cpp)
void move_cmd_add2(u8* hv, u8* o);                   // 0xe4bc8 (play_fx2.cpp)
void move_cmd_remove2(u8* hv, u8* o);                // 0xe4aa4 (play_fx2.cpp)
void medusa_script_step_c9(u8* o);                   // 0x11b678 (medusa_c9.cpp)

namespace {
be<u32>& w(void* base, u32 off) { return *reinterpret_cast<be<u32>*>(static_cast<u8*>(base) + off); }
u8* p8(u32 a) { return ptr<u8>(a); }
// the object of a handle with any tag (null: stale or none)
u8* entry_obj(u32 h) {
    u8* e = p8(u32(g_00577518) + 8 + (h & 0x1ff) * 12);
    return u32(w(e, 0)) == h ? p8(w(e, 8)) : nullptr;
}
// the object of the command's handle (+0x64; null: a flagged or stale handle)
u8* command_obj(u8* o) {
    const u32 h = w(o, 0x64);
    return (h & 0xe0000000u) ? nullptr : entry_obj(h);
}
}  // namespace

// @gow2 001185fc  a Medusa state's effect (+4) told to stop (+4 |= 2) unless the running script's level is held (its
// +8 bit 2)
void medusa_state_fx_stop_c10(u8* s) {
    u8* fx = entry_obj(w(s, 4));
    if (!fx) return;
    auto* lvl = reinterpret_cast<u8*>(engine::c4_obj_parent_level(ptr<engine::ObjHdr>(u32(g_007eec6c))));
    if (u16(*reinterpret_cast<be<u16>*>(lvl + 8)) & 2) return;
    w(fx, 4) = u32(w(fx, 4)) | 2u;
}

// @gow2 00118a84  a Medusa state given back to its pool (the one of its heap)
void medusa_state_free_c10(u8* s) {
    if (mem::Pool* p = engine::dyna_pool_find(g_0058db78 + 0xc, mem::heap_of(addr_of(s)))) mem::pool_free(p, s);
}

// @gow2 00118ae8  a Medusa state from the pool of the level's heap (+0x9c; 0 without one)
u8* medusa_state_alloc_c10(u8* level) {
    mem::Pool* p = engine::dyna_pool_find(g_0058db78 + 0xc, ptr<mem::Heap>(u32(w(level, 0x9c))));
    return p ? static_cast<u8*>(mem::pool_alloc(p)) : nullptr;
}

// @gow2 00118e00  (C4Obj release) a Medusa script's state (+0x50) stopped and freed, the command taken off its
// creature's hit volumes
void medusa_script_release_c10(u8* o) {
    if (u8* s = p8(w(o, 0x50))) {
        medusa_state_fx_stop_c10(s);
        medusa_state_free_c10(s);
    }
    w(o, 0x50) = 0u;
    if (u8* c = command_obj(o)) move_cmd_remove2(p8(w(c, 0x1c0)), o);
}

// @gow2 00119cd0  SCR_EyeBeam's run: a command like it already waiting (kind 2) and still running (+4 bit 2) hands
// its state over; else the creature's move (+0x68) +0x2b4 bit 2 is cleared and a state made in class 22's level for
// the record (+0x6c). The run is the Medusa step (0x11b678), the release the one above; the command added to the
// creature's hit volumes. NB the handle is not checked (the PS3 reads through a null creature); the PC returns.
void scr_eye_beam_c10(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    u8* c = command_obj(o);
    if (!c) return;
    u8* hv = p8(w(c, 0x1c0));
    u8* other = move_cmd_find_like2(hv, o, 2);
    if (other && (u16(*reinterpret_cast<be<u16>*>(other + 4)) & 2)) {
        w(o, 0x50) = u32(w(other, 0x50));
        w(other, 0x50) = 0u;
    } else {
        u8* mv = p8(w(o, 0x68));
        w(mv, 0x2b4) = u32(w(mv, 0x2b4)) & ~2u;
        const u32 rec = w(o, 0x6c);
        engine::ObjClass* c22 = engine::class_by_type(22);
        u8* s = medusa_state_alloc_c10(p8(c22->vt->slot_48(c22)));
        medusa_state_init_c11(s, c, p8(rec));
        w(o, 0x50) = addr_of(s);
    }
    *reinterpret_cast<bfn<void(u8*)>*>(o + 0x3c) = medusa_script_step_c9;
    *reinterpret_cast<bfn<void(u8*)>*>(o + 0x48) = medusa_script_release_c10;
    move_cmd_add2(hv, o);
}

}  // namespace gowc::game
