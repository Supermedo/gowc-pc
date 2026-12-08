// SuperMedo God of War Collection PC - decompiled GOW1: two small per-creature objects of the 0xd7aec unit:
// the group link (0x1c bytes, vtable 0x4d2ad0; the creature's +0x308): the group the creature is a member of
// and its member counts, with limits from the creature's template; and the walker (0x68 bytes, pool slots of
// 0x70; the creature's +0x30c): a matrix the walker follows (its vtable is the creature's own, 0x4d2xxx).
#include "gow1/game/creature_group_link.h"
#include "gow1/engine/object.h"
#include "gow1/mem/heap.h"

#include <cstring>

namespace gowc::game {

u8* level_perm_or_innermost();   // 0x36de8 level_loader.cpp

struct GroupLink {
    bep<const void> vt;   // 0x00 0x4d2ad0
    bep<u8> owner;        // 0x04 the creature
    bep<u8> _08;          // 0x08 (its +0x74 cleared by the reset)
    bep<u8> group;        // 0x0c the group the creature is a member of (0: none)
    be<u16> _10;          // 0x10 counts (0 at the reset; _10 plus a step may not pass the template's +0x246)
    be<u16> _12;          // 0x12
    be<u16> _14;          // 0x14
    be<u16> _16;          // 0x16 the template's +0x248
    be<u16> _18;          // 0x18 the template's +0x24a
    u8 _1a;               // 0x1a 0
    u8 _1b;
};
GOWC_SIZE(GroupLink, 0x1c);

bep<mem::Pool> g_group_link_pool;   // @gow1 00560a3c
bep<mem::Pool> g_walker_pool;       // @gow1 00560a40

namespace {

// the creature's template data (its +0x2fc entry's +8)
u8* owner_tdata(const GroupLink* l) {
    u8* tmpl = *reinterpret_cast<bep<u8>*>(l->owner.get() + 0x2fc);
    return *reinterpret_cast<bep<u8>*>(tmpl + 8);
}

// a group's two member lists: creatures whose object (+4) has +0xec bit 0 clear at +0xd8 (count +0x1a0),
// the others at +0x10 (count +0x1a1)
bool member_second_list(u8* creature) {
    u8* o = *reinterpret_cast<bep<u8>*>(creature + 4);
    return (u32(*reinterpret_cast<be<u32>*>(o + 0xec)) & 1) != 0;
}
bep<u8>* member_list(u8* group, bool second) {
    return reinterpret_cast<bep<u8>*>(group + (second ? 0x10 : 0xd8));
}
u8& member_count(u8* group, bool second) { return group[second ? 0x1a1 : 0x1a0]; }

// the 0x3f4 message a group's members get when one of the other list leaves
struct MemberLeftMsg {
    be<u16> id;      // 0x00 0x3f4
    u8 _02[2];
    be<u32> value;   // 0x04 the +8 of the first node of the leaver's +0xf4 ring with the top 3 bits clear
    be<u32> _08;     // 0x08 0
    be<u32> _0c;     // 0x0c 0
    be<u32> _10;     // 0x10 0
};

// @gow1 0002b45c  the creature added to the group's members (once)
void group_member_add(u8* group, u8* creature) {
    const bool second = member_second_list(creature);
    bep<u8>* list = member_list(group, second);
    u8& n = member_count(group, second);
    for (u32 i = 0; i < n; ++i)
        if (list[i].get() == creature) return;
    list[n] = creature;
    n = u8(n + 1);
}

// @gow1 0002b738  the creature taken off the group's members; the members of the other list are told
void group_member_remove(u8* group, u8* creature) {
    const bool second = member_second_list(creature);
    bep<u8>* list = member_list(group, second);
    u8& n = member_count(group, second);
    u32 idx = 0;
    for (;; ++idx) {
        if (idx >= n) return;
        if (list[idx].get() == creature) break;
    }
    u32 value = 0;
    u8* o = *reinterpret_cast<bep<u8>*>(creature + 4);
    if (u8* head = *reinterpret_cast<bep<u8>*>(o + 0xf4)) {
        for (u8* nd = *reinterpret_cast<bep<u8>*>(head); nd != head; nd = *reinterpret_cast<bep<u8>*>(nd)) {
            const u32 v = *reinterpret_cast<be<u32>*>(nd + 8);
            if ((v & 0xe0000000u) == 0) {
                value = v;
                break;
            }
        }
    }
    MemberLeftMsg msg{};
    msg.id = 0x3f4;
    msg.value = value;
    engine::ObjClass* sys = ::g_006cffd0[21];   // 0x6d0024
    bep<u8>* other = member_list(group, !second);
    for (u32 i = 0; i < member_count(group, !second); ++i)
        engine::message_post(sys, *reinterpret_cast<bep<u8>*>(other[i].get() + 4), &msg);
    std::memmove(&list[idx], &list[idx + 1], (u32(n) - idx - 1) * 4);
    n = u8(n - 1);
}

}  // namespace

// @gow1 000d7aec
void group_link_load_16(GroupLink* l) { l->_16 = u16(*reinterpret_cast<be<u16>*>(owner_tdata(l) + 0x248)); }

// @gow1 000d7b04
void group_link_load_18(GroupLink* l) { l->_18 = u16(*reinterpret_cast<be<u16>*>(owner_tdata(l) + 0x24a)); }

// @gow1 000d7b1c  _10 + n still within the template's +0x246
bool group_link_fits(const GroupLink* l, s32 n) {
    return s32(u16(l->_10)) + n <= s32(u16(*reinterpret_cast<be<u16>*>(owner_tdata(l) + 0x246)));
}

// @gow1 000d7b4c @gow2-open 000e194c  the creature moved from its group to g (either may be null)
void group_link_set(GroupLink* l, u8* g) {
    u8* cur = l->group;
    if (cur == g) return;
    if (cur) group_member_remove(cur, l->owner.get());
    l->group = g;
    if (g) group_member_add(g, l->owner.get());
}

// @gow1 000d7bcc
void group_link_reset(GroupLink* l) {
    if (u8* o = l->_08) *reinterpret_cast<be<u32>*>(o + 0x74) = 0;
    if (l->group) group_link_set(l, nullptr);
    l->_10 = 0;
    l->_12 = 0;
    l->_14 = 0;
    group_link_load_16(l);
    group_link_load_18(l);
}

namespace {

// @gow1 003606d8 @gow2-open 003a6c80  @gow1 0036069c @gow2-open 003a6c44
void group_link_destruct(GroupLink* l);
void group_link_destroy(GroupLink* l);

using VFn = void (*)(GroupLink*);
const VFn k_group_link_vt[] = {group_link_destruct, group_link_destroy};   // @gow1 004d2ad0 @gow2-twin 00512060

void group_link_destruct(GroupLink* l) {
    l->vt = k_group_link_vt;
    group_link_set(l, nullptr);
}

}  // namespace

// @gow1 000d7d3c
void group_link_free(GroupLink* l) { mem::pool_free(g_group_link_pool.get(), l); }

namespace {
void group_link_destroy(GroupLink* l) {
    l->vt = k_group_link_vt;
    group_link_set(l, nullptr);
    group_link_free(l);
}
}  // namespace

// @gow1 000d7c48 @gow2-open 000e1a90 @gow2-open 000e1ab4 @gow1 000d7c6c  for the creature, then reset
void group_link_construct(GroupLink* l, u8* owner) {
    l->vt = k_group_link_vt;
    l->owner = owner;
    l->group = nullptr;
    l->_08 = nullptr;
    l->_1a = 0;
    group_link_reset(l);
}

// @gow1 000d7c90
void group_link_pool_destroy() {
    mem::pool_destroy(g_group_link_pool.get());
    g_group_link_pool = nullptr;
}

// @gow1 000d7ccc  0x20-byte slots, 32 then 8 more at a time, on the permanent level's heap
void group_link_pool_create() {
    if (g_group_link_pool) return;
    u8* level = level_perm_or_innermost();
    g_group_link_pool = mem::pool_create(reinterpret_cast<bep<mem::Heap>*>(level + 0x74)->get(), 0x20, 0x20, 8, 0x10);
}

// @gow1 000d7d6c  (the size argument is not used)
GroupLink* group_link_alloc(u32) {
    if (!g_group_link_pool) group_link_pool_create();
    return static_cast<GroupLink*>(mem::pool_alloc(g_group_link_pool.get()));
}

// ---- the walker (0x68 bytes)

// @gow1 000d7ddc @gow2-twin 000e1e98  the walker's matrix (+4) set
void walker_set_matrix(u8* w, const engine::Mat4* m) { std::memcpy(w + 4, m, sizeof(engine::Mat4)); }

// @gow1 000d7e6c
void walker_pool_destroy() {
    mem::pool_destroy(g_walker_pool.get());
    g_walker_pool = nullptr;
}

// @gow1 000d7ea8  0x70-byte slots, 16 then 8 more at a time, on the permanent level's heap
void walker_pool_create() {
    if (g_walker_pool) return;
    u8* level = level_perm_or_innermost();
    g_walker_pool = mem::pool_create(reinterpret_cast<bep<mem::Heap>*>(level + 0x74)->get(), 0x70, 0x10, 8, 0x10);
}

// @gow1 000d7f18
void walker_free(void* w) { mem::pool_free(g_walker_pool.get(), w); }

// @gow1 000d7f48  (the size argument is not used)
void* walker_alloc(u32) {
    if (!g_walker_pool) walker_pool_create();
    return mem::pool_alloc(g_walker_pool.get());
}

}  // namespace gowc::game
