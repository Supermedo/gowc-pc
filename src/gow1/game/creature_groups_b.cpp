// SuperMedo God of War Collection PC - decompiled GOW1: two creature groups found close together are merged
// (A's game_systems.cpp groups_frame calls it). A group keeps two lists of its creatures:
// +0x10 (count: the byte at +0x1a1) and +0xd8 (count: the byte at +0x1a0).
#include "gow1/engine/object.h"
#include "gow1/engine/util_rng.h"
#include "gow1/game/creature_group_link.h"

namespace gowc::game {

// Every creature of `from` (both lists) whose group link (its vtable slot 15) exists joins group `to`.
// @gow1 0002b1cc
void group_merge_into(void* to, void* from) {
    u8* g = static_cast<u8*>(from);
    auto join = [to](u32 creature) {
        auto* link = static_cast<GroupLink*>(engine::vcall<void*>(ptr<void>(creature), 15));
        if (link) group_link_set(link, static_cast<u8*>(to));
    };
    for (u32 i = 0; i < g[0x1a1]; ++i) join(*reinterpret_cast<be<u32>*>(g + 0x10 + i * 4));
    for (u32 i = 0; i < g[0x1a0]; ++i) join(*reinterpret_cast<be<u32>*>(g + 0xd8 + i * 4));
}

}  // namespace gowc::game


namespace gowc::game {

// @gow1 0002b564  a creature of a group picked at random: team 1 from the +0x10 list, else from the +0xd8 list
// (null when that list is empty)
u8* group_random_member(u8* g, u32 team) {
    if (team == 1) {
        const u8 n = g[0x1a1];
        if (n == 0) return nullptr;
        const s32 i = engine::rng_below(&engine::g_rng, n);
        return ptr<u8>(u32(*reinterpret_cast<be<u32>*>(g + 0x10 + i * 4)));
    }
    const u8 n = g[0x1a0];
    if (n == 0) return nullptr;
    const s32 i = engine::rng_below(&engine::g_rng, n);
    return ptr<u8>(u32(*reinterpret_cast<be<u32>*>(g + 0xd8 + i * 4)));
}

}  // namespace gowc::game
