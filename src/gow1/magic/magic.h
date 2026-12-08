// SuperMedo God of War Collection PC - decompiled GOW1: helpers shared by the player's magic (lightning,
// Medusa's Gaze, the Berserk Blade, Raise the Dead, the Sonic Scream): the object handle table, the player
// object, field access for structures nobody has typed yet.
#pragma once
#include "gowc/types.h"
#include "gow1/engine/object.h"

// owned by other subsystems (not decompiled yet, or internal to their files)
extern "C" {
extern gowc::bep<void> g_0053a6b4;              // the object handle table (level_loader.cpp)
extern gowc::be<gowc::u32> g_player_obj;          // the player object: +4 its creature, +8 its input
extern gowc::be<gowc::f32> g_0052b750;          // the frame's scaled step (seconds)
}

namespace gowc::magic {

template <class T>
T& fld(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }

// an entry of the object handle table (0x1808 bytes: serial, free, 0x200 entries; actor.cpp's HandleTable)
struct HandleEntry {
    be<u32> handle;                  // 0x00 the live handle
    bep<engine::Instance> instance;  // 0x04
    bep<void> obj;                   // 0x08 the object the handle names (an actor: +4 its instance)
};
GOWC_SIZE(HandleEntry, 0x0c);

// the entry a handle's index names (whether or not it is still that handle's)
inline HandleEntry* handle_entry(u32 h) {
    return ptr<HandleEntry>(addr_of(g_0053a6b4.get()) + 8 + (h & 0x1ff) * 12);
}
// the object a live handle names (kind bits 0 and the entry still holds it), else null (inlined everywhere)
inline void* handle_obj(u32 h) {
    if (h & 0xe0000000) return nullptr;
    HandleEntry* e = handle_entry(h);
    if (u32(e->handle) != h) return nullptr;
    return e->obj.get();
}

// the player object and its creature (+4); an actor's instance is at +4
inline u8* player() { return ptr<u8>(u32(g_player_obj)); }
inline u8* player_creature() { return ptr<u8>(u32(fld<be<u32>>(player(), 4))); }
inline engine::Instance* instance_of(void* actor) { return fld<bep<engine::Instance>>(actor, 4).get(); }

// an instance's position (its local matrix's row 3)
inline const be<f32>* position(engine::Instance* in) { return &in->local.m[12]; }

// the local matrix set to the identity with `pos` as row 3
inline void set_identity_at(engine::Instance* in, f32 x, f32 y, f32 z, f32 w) {
    be<f32>* m = in->local.m;
    m[0] = 1.0f, m[1] = 0.0f, m[2] = 0.0f, m[3] = 0.0f;
    m[4] = 0.0f, m[5] = 1.0f, m[6] = 0.0f, m[7] = 0.0f;
    m[8] = 0.0f, m[9] = 0.0f, m[10] = 1.0f, m[11] = 0.0f;
    m[12] = x, m[13] = y, m[14] = z, m[15] = w;
}

// magic_points.cpp
s32 magic_affordable(void* player, f32 points);   // 0x71e08 the player has that much magic (or it is free)
s32 magic_ready(void* player, be<u32>* ready);    // 0x71e98 the selected magic can be cast now

}  // namespace gowc::magic
