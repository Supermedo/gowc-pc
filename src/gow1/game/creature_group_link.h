// SuperMedo God of War Collection PC - decompiled GOW1: the creature's group link (+0x308) and walker (+0x30c)
// (game/creature_group_link.cpp).
#pragma once
#include "gowc/types.h"

namespace gowc::engine {
struct Mat4;
}

namespace gowc::game {

struct GroupLink;   // 0x1c bytes, layout in creature_group_link.cpp

GroupLink* group_link_alloc(u32 size);                   // 0xd7d6c (size not used)
void group_link_construct(GroupLink* l, u8* owner);      // 0xd7c48
void group_link_reset(GroupLink* l);                     // 0xd7bcc
void group_link_set(GroupLink* l, u8* group);            // 0xd7b4c
void* walker_alloc(u32 size);                            // 0xd7f48 (size not used)
void walker_set_matrix(u8* w, const engine::Mat4* m);    // 0xd7ddc
void walker_free(void* w);                               // 0xd7f18

}  // namespace gowc::game
