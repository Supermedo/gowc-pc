// SuperMedo God of War Collection PC - decompiled GOW2: a reactive object's end (state 6) and the store of its
// live state into its level's record. Checked against the asm.
#include "gowc/types.h"
#include "gow1/engine/object.h"
#include "gow1/game/actor.h"


namespace gowc::game {
void live9_state_fill2(u8* out, u8* o);   // 0x98584 (records_save2.cpp)
u8* visited_record_of2(u32 level);        // 0xf4648 (script_spawn2.cpp)

namespace {
u32 word(const void* p, u32 off) { return *reinterpret_cast<const be<u32>*>(static_cast<const u8*>(p) + off); }
}  // namespace

// @gow2 000f65fc  the saved entry (its level's record list +0x68, by the definition's +0x20 node id) of instance
// `in` takes the 20 live-state bytes `st` at +0x16, its object +0xc is cleared and it counts as saved (+0x10 1);
// 0 when the level has no record or no entry
s32 saved_live9_store_b177(engine::Instance* in, const u8* st) {
    engine::ObjClass* c1 = engine::obj_class_by_index(engine::kClassInstance);
    auto* lvl = static_cast<u8*>(c1->vt->slot_50(c1, reinterpret_cast<engine::ObjHdr*>(in)));
    u8* r = visited_record_of2(word(lvl, 0x88));
    if (!r) return 0;
    u8* head = r + 0x68;
    const u16 id = *reinterpret_cast<const be<u16>*>(ptr<u8>(word(in, 0x1c)) + 0x20);
    for (u32 n = word(head, 0); n != addr_of(head); n = word(ptr<u8>(n), 0)) {
        u8* o = n ? ptr<u8>(n - 4) : nullptr;
        if (u16(*reinterpret_cast<be<u16>*>(o + 0x14)) != id) continue;
        *reinterpret_cast<be<u32>*>(o + 0xc) = 0u;
        for (u32 i = 0; i < 0x14; ++i) o[0x16 + i] = st[i];
        *reinterpret_cast<be<u32>*>(o + 0x10) = 1u;
        return 1;
    }
    return 0;
}

// @gow2 00098804  a reactive object done (state 6): its actor's (+4) +0x164 set to 0, then its live state (0x98584)
// stored in the level's record for the actor's instance
void reactive_done_b177(u8* o) {
    u8 st[0x28];
    engine::actor_set_164(ptr<engine::Actor>(word(o, 4)), 0.0f);
    live9_state_fill2(st, o);
    saved_live9_store_b177(ptr<engine::Instance>(word(ptr<u8>(word(o, 4)), 4)), st);
}

}  // namespace gowc::game
