// SuperMedo God of War Collection PC - decompiled GOW1 (P24): frame arenas (see frame_arena.h).
#include "gow1/mem/frame_arena.h"

#include "gow1/mem/heap.h"
#include "gow1/render/vif_packet.h"

extern "C" {
extern gowc::u8 g_006d2120[0x14];   // list head {next, prev}, then three arenas
}

namespace gowc::mem {

namespace {

struct ListNode {          // node of g_frame_arenas (from the 12-byte pool)
    bep<ListNode> next;
    bep<ListNode> prev;
    bep<FrameArenaEntry> entry;
};

ListNode* list_head() { return reinterpret_cast<ListNode*>(g_006d2120); }
bep<Arena>& list_arena(u32 off) { return *reinterpret_cast<bep<Arena>*>(g_006d2120 + off); }

void arena_construct(Arena* a) {   // inlined in every creator
    a->flags = 0;
    for (auto& m : a->marks) m = -1;
    a->_648 = 0;
    a->_650 = 0;
}

}  // namespace

// ---- Arena (vtable 0x4d4988)
// @gow1 003819b4 @gow2 00418b54
void arena_dtor(Arena* a) {
    a->vt = &g_arena_vt;
    if (u32(a->flags) & kArenaOwnsBuffer) mem::free(a->base);
}
// @gow1 0038195c @gow2 00418afc
void arena_destroy(Arena* a) {
    arena_dtor(a);
    free_checked(a);
}
// @gow1 00381958
void arena_swap(Arena*) {}
const ArenaVt g_arena_vt = {arena_dtor, arena_destroy, arena_swap};   // @gow1 004d4988 @gow2 005156a0

// ---- DoubleArena (vtable 0x4d5288)
// @gow1 00170694 @gow2 00266454
void double_arena_swap(DoubleArena* a) {
    const u32 n = a->half_words;
    u8* base = a->base;
    // what the ending frame left unused (in words): measured from lo_start and from the half's top
    s32 low = a->half ? s32(a->lo_start.get() - base) : s32(a->lo_start.get() - (base + n * 4));
    u8* half_end = base + (a->half ? n * 4 : n * 8);
    s32 high = s32(half_end - a->hi.get());
    u32 total = u32((high >> 2) + (low >> 2));
    a->free_words = total;
    if (u32(a->max_free_words) < total) a->max_free_words = total;
    // flip to the other half
    u8* start = base + (a->half ? n * 4 : 0);
    a->half = 1 - u32(a->half);
    a->hi = start + n * 4;
    a->lo_start = start;
    a->lo = start;
    for (auto& m : a->marks) m = -1;
}
// @gow1 00388f3c @gow2 0042166c
void double_arena_dtor(Arena* a) { arena_dtor(a); }
// @gow1 00388f84 @gow2 004216b4
void double_arena_destroy(Arena* a) {
    arena_dtor(a);
    free_checked(a);
}
const ArenaVt g_double_arena_vt = {   // @gow1 004d5288 @gow2 00516000
    double_arena_dtor, double_arena_destroy, reinterpret_cast<void (*)(Arena*)>(double_arena_swap)};

// ---- DoubleArenaStats (vtable 0x4d7840): measures the frame's use before swapping
// @gow1 003a67cc @gow2 00435c38
void double_arena_stats_swap(Arena* self) {
    auto* a = static_cast<DoubleArenaStats*>(self);
    const u32 n = a->half_words;
    u8* start = a->base.get() + (a->half ? n * 4 : 0);
    s32 lo_used = s32(a->lo.get() - start) >> 2;
    s32 hi_used = s32((start + n * 4) - a->hi.get()) >> 2;
    s32 used = (lo_used + hi_used) >> 2;
    a->used = used;
    if (s32(a->peak) < used) a->peak = used;
    double_arena_swap(a);
}
// @gow1 003a685c @gow2 00435cc8
void double_arena_stats_dtor(Arena* a) { arena_dtor(a); }
// @gow1 003a6744 @gow2 00435bb0
void double_arena_stats_destroy(Arena* a) {
    arena_dtor(a);
    free_checked(a);
}
const ArenaVt g_double_arena_stats_vt = {   // @gow1 004d7840 @gow2 00517f40
    double_arena_stats_dtor, double_arena_stats_destroy, double_arena_stats_swap};

// ---- registration: the list stays sorted by priority; a new entry goes before the first entry whose
// priority is not lower
// @gow1 001dcfac @gow2 002d5d20
void frame_arena_register(FrameArenaEntry* e) {
    ListNode* head = list_head();
    ListNode* n = head->next;
    while (n != head && u32(n->entry->priority) < u32(e->priority)) n = n->next;
    auto* node = static_cast<ListNode*>(pool_alloc(g_heaps.pool_12));
    node->entry = e;
    ListNode* prev = n->prev;
    node->next = n;
    n->prev = node;
    node->prev = prev;
    prev->next = node;
}

void double_arena_setup(DoubleArena* a, u32 size) {   // inlined in its creators
    arena_construct(a);
    const u32 bytes = size & ~0x3fu;
    u8* buf = static_cast<u8*>(heap_alloc(heap_current(), (bytes * 2) & ~0x7fu, 0x40));
    a->base = buf;
    a->flags = u32(a->flags) | kArenaOwnsBuffer;
    a->hi = buf + bytes * 2;      // the Arena constructor sees the whole buffer...
    a->lo_start = buf;
    a->lo = buf;
    a->vt = &g_double_arena_vt;   // ...the DoubleArena starts in the first half
    a->half = 1;
    a->hi = buf + (bytes >> 2) * 4;
    a->free_words = 0;
    a->max_free_words = 0;
    a->half_words = bytes >> 2;
}

static void register_new(Arena* a, u32 priority, void (*cb)(), u32 arg) {
    auto* e = static_cast<FrameArenaEntry*>(alloc(sizeof(FrameArenaEntry)));
    e->arena = a;
    e->priority = priority;
    e->callback = cb;
    e->arg = arg;
    frame_arena_register(e);
}

// @gow1 001dd440 @gow2 002d61ac
DoubleArenaStats* frame_arena_create_stats(u32 size, u32 priority, void (*cb)(), u32 arg) {
    auto* a = static_cast<DoubleArenaStats*>(alloc(sizeof(DoubleArenaStats)));
    a->vt = &g_arena_vt;
    double_arena_setup(a, size);
    a->vt = &g_double_arena_stats_vt;
    a->peak = 0;
    a->used = 0;
    register_new(a, priority, cb, arg);
    return a;
}

// @gow1 001dd5e8 @gow2 002d6354
DoubleArena* frame_arena_create(u32 size, u32 priority, void (*cb)(), u32 arg) {
    auto* a = static_cast<DoubleArena*>(alloc(sizeof(DoubleArena)));
    a->vt = &g_arena_vt;
    double_arena_setup(a, size);
    register_new(a, priority, cb, arg);
    return a;
}

// two swapped arenas with their per-frame callbacks, and one 5 KB arena that is not swapped
// @gow1 001dd76c @gow2 002d64d8
void frame_arenas_init() {
    list_arena(0x08) = frame_arena_create(0x200, 0, render::gs_frame_state_packet, 0);
    list_arena(0x0c) = frame_arena_create(0x200, 2, render::gs_frame_end_packet, 0);
    auto* a = static_cast<Arena*>(alloc(sizeof(Arena)));
    a->vt = &g_arena_vt;
    arena_construct(a);
    u8* buf = static_cast<u8*>(heap_alloc(heap_current(), 0x1400, 0x40));
    a->hi = buf + 0x1400;
    a->flags = u32(a->flags) | kArenaOwnsBuffer;
    a->base = buf;
    a->lo_start = buf;
    a->lo = buf;
    list_arena(0x10) = a;
}

}  // namespace gowc::mem
