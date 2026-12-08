// SuperMedo God of War Collection PC - decompiled GOW2: small pieces of the Medusa magic. Each
// checked against the asm.
//
// The Medusa state g_0058db78: +4 kept (nonzero: the magic's level stays), +0x24 the scripts still holding it.
#include "gowc/types.h"
#include "gow1/engine/object.h"
#include "gow1/engine/world_level.h"

namespace gowc::engine {
void instance_detach2(Instance* in, Instance* child, u32 keep);   // 0x24d574 (instance_put2.cpp)
}  // namespace gowc::engine

extern "C" {
extern gowc::be<gowc::u32> g_00577968;   // the player
extern gowc::be<gowc::u32> g_00577518;   // the object handle table
extern gowc::u8 g_0058db78[0x28];        // the Medusa magic's state
}

namespace gowc::game {
engine::WorldLevel* level_medusa2();  // 0x1186a4 (hero_stats2.cpp)
void medusa_end_c10(u8* creature);
u32 medusa_step_c10(u8* st, u8* c);   // 0x11ac18 (medusa_c10.cpp)

namespace {
be<u32>& w(void* base, u32 off) { return *reinterpret_cast<be<u32>*>(static_cast<u8*>(base) + off); }
u8* p8(u32 a) { return ptr<u8>(a); }

// the object of a handle (null: a flagged or stale handle, or none)
u8* handle_obj(u32 h) {
    if (h & 0xe0000000u) return nullptr;
    u8* e = p8(u32(g_00577518) + 8 + (h & 0x1ff) * 12);
    return u32(w(e, 0)) == h ? p8(w(e, 8)) : nullptr;
}
}  // namespace

// @gow2 001184a8  the player's current target word: its instance's slot 14 record, +8 then +0xc (0 without a player
// or a record)
u32 player_slot14_target_c9() {
    u8* pl = p8(u32(g_00577968));
    if (!pl) return 0;
    u8* in = p8(w(pl, 4));
    u8* r = p8(engine::vcall<u32>(in, 14));
    u8* v = p8(w(r, 8));
    return v ? u32(w(v, 0xc)) : 0u;
}

// @gow2 00118b9c  a Medusa script let go: one holder fewer; at the last the magic ends (on the handle's object, null
// when stale)
void medusa_hold_release_c9(u8* o) {
    u8* c = handle_obj(w(o, 0x64));
    const u32 n = u32(w(g_0058db78, 0x24)) - 1;
    w(g_0058db78, 0x24) = n;
    if (n) return;
    medusa_end_c10(c);
}

// @gow2 001191f0  unless kept, the Medusa level's object is told (slot 0x40) and class 22's slot 0x44 runs
void medusa_level_drop_c9() {
    if (w(g_0058db78, 4)) return;
    auto* hd = ptr<engine::ObjHdr>(addr_of(level_medusa2()) + 4);
    engine::ObjClass* lc = engine::obj_class_of(hd);
    lc->vt->slot_40(lc, hd);
    engine::ObjClass* c22 = engine::class_by_type(22);
    c22->vt->slot_44(c22);
}

// @gow2 0011b678  a Medusa script's step on its state (+0x50) and the handle's object; when it took, the record
// (+0x68) gets flag 2 at +0x2b4
void medusa_script_step_c9(u8* o) {
    u8* c = handle_obj(w(o, 0x64));
    if (medusa_step_c10(p8(w(o, 0x50)), c)) w(p8(w(o, 0x68)), 0x2b4) = u32(w(p8(w(o, 0x68)), 0x2b4)) | 2u;
}


// @gow2 00118760  the Medusa magic ended (`creature` is not read): its effect (the state's +8
// handle, when live) is taken off the player's current target (0x1184a8; kept, 1) and told to stop (+4 |= 2); the
// handle forgotten
void medusa_end_c10(u8*) {
    u8* st = g_0058db78;
    const u32 h = w(st, 8);
    u8* e = p8(u32(g_00577518) + 8 + (h & 0x1ff) * 12);
    if (u32(w(e, 0)) != h) return;
    u8* fx = p8(w(e, 8));
    if (!fx) return;
    if (const u32 t = player_slot14_target_c9())
        engine::instance_detach2(ptr<engine::Instance>(t), ptr<engine::Instance>(u32(w(fx, 0x10))), 1);
    w(fx, 4) = u32(w(fx, 4)) | 2u;
    w(st, 8) = 0u;
}

}  // namespace gowc::game
