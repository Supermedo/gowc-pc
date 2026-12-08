// SuperMedo God of War Collection PC - decompiled GOW1: static initializers of units whose only start-up
// work is giving a few globals their first values (each unit's __static_initialization_and_destruction_0
// body and its .ctors wrapper). Grouped here; the globals belong to the packages named per unit and get
// proper types when those units are decompiled.
#include <initializer_list>

#include "gowc/types.h"
#include "gow1/engine/c30_factory.h"
#include "gow1/mem/heap.h"

extern "C" {
extern gowc::u8 g_006d3148[], g_006d2120[], g_00562688[], g_005624c8[], g_005624a4[], g_005622d0[];
extern gowc::u8 g_00563758[], g_006a0fe4[], g_0069e7e8[], g_006cfe0c[], g_006cffa0[], g_006d0430[0x6c], g_006d16c8[];
extern gowc::u8 g_006d3158[], g_006cffd0[0x420], g_006cfd4c[], g_0069e1b4[], g_00563a64[],
    g_00563a08[];
}

#include "gow1/engine/heap_array.h"
#include "gow1/engine/level_file.h"
#include "gow1/magic/raise_dead.h"

namespace gowc::boot {

namespace {
be<u32>& word(u8* base, u32 off) { return *reinterpret_cast<be<u32>*>(base + off); }
be<u16>& half(u8* base, u32 off) { return *reinterpret_cast<be<u16>*>(base + off); }
be<f32>& real(u8* base, u32 off) { return *reinterpret_cast<be<f32>*>(base + off); }
// an empty intrusive list head: next and prev point at itself
void empty_list(u8* head) {
    u32 self = u32(uintptr_t(head));
    word(head, 4) = self;
    word(head, 0) = self;
}
// return every node of a list (first word: next) to the node pool 0x699504, then empty the list
void free_pool_list(u8* head) {
    u32 self = u32(uintptr_t(head));
    for (u32 n = word(head, 0); n != self;) {
        u32 next = *reinterpret_cast<be<u32>*>(uintptr_t(n));
        mem::pool_free(mem::g_heaps.pool_12, reinterpret_cast<void*>(uintptr_t(n)));
        n = next;
    }
    empty_list(head);
}
}  // namespace

// P26 renderer (0x6d3158): two "none" handles
// @gow1 001fcad8 @gow2 00156110
static void init_001fcad8(int i, int p) {
    if (i != 1 || p != 0xffff) return;
    half(g_006d3158, 2) = 0xffff;
    half(g_006d3158, 0) = 0xffff;
}
// @gow1 001fcb04 @gow2 0015613c
void data_static_init_001fcb04() { init_001fcad8(1, 0xffff); }

// P23 (0x6d0c40)
// @gow1 001cea74
static void init_001cea74(int i, int p) {
    if (i != 1 || p != 0xffff) return;
    engine::g_level_stacks.frame_top = -1;
    engine::g_level_stacks.heap_top = -1;
}
// @gow1 001ceaa0
void data_static_init_001ceaa0() { init_001cea74(1, 0xffff); }

// P22 (0x6cffd0 + 0x400): two ranges 0..10 and a 0x7fff limit
// @gow1 001bd8b4 @gow2 002b23c8
static void init_001bd8b4(int i, int p) {
    if (i != 1 || p != 0xffff) return;
    word(g_006cffd0, 0x410) = 0x7fff;
    word(g_006cffd0, 0x404) = 0;
    word(g_006cffd0, 0x40c) = 10;
    word(g_006cffd0, 0x400) = 0;
    word(g_006cffd0, 0x408) = 10;
}
// @gow1 001bd8f4 @gow2 002b2408
void data_static_init_001bd8f4() { init_001bd8b4(1, 0xffff); }

// P21 (0x6cfd4c + 0x88): an empty list
// @gow1 001aef50
static void init_001aef50(int i, int p) {
    if (i == 1 && p == 0xffff) empty_list(g_006cfd4c + 0x88);
}
// @gow1 001aef7c
void data_static_init_001aef7c() { init_001aef50(1, 0xffff); }

// P18 (0x69e1b4)
// @gow1 0016ffd0
static void init_0016ffd0(int i, int p) {
    if (i == 1 && p == 0xffff) word(g_0069e1b4, 0x10) = 0xffffffffu;
}
// @gow1 0016fff8
void data_static_init_0016fff8() { init_0016ffd0(1, 0xffff); }

// P15 (0x563a64): {0.5, 1, 4, 4}
// @gow1 0014c3b8 @gow2 0023eb78
static void init_0014c3b8(int i, int p) {
    if (i != 1 || p != 0xffff) return;
    real(g_00563a64, 0xc) = 4.0f;
    real(g_00563a64, 0) = 0.5f;
    real(g_00563a64, 4) = 1.0f;
    real(g_00563a64, 8) = 4.0f;
}
// @gow1 0014c3f4 @gow2 0023ebb4
void data_static_init_0014c3f4() { init_0014c3b8(1, 0xffff); }

// P15 (0x563a08): {-1, -1, -1, -1}
// @gow1 0014263c @gow2 00235168
static void init_0014263c(int i, int p) {
    if (i != 1 || p != 0xffff) return;
    for (u32 off : {0xcu, 0u, 4u, 8u}) real(g_00563a08, off) = -1.0f;
}
// @gow1 00142670 @gow2-open 0022e0ec @gow2 0023519c
void data_static_init_00142670() { init_0014263c(1, 0xffff); }

// P26 renderer (0x6d3148): an owned buffer {pointer, size}, freed at exit
// @gow1 001ef7c4
static void init_001ef7c4(int i, int p) {
    if (i == 1) {
        if (p != 0xffff) return;
        word(g_006d3148, 4) = 0;
        word(g_006d3148, 0) = 0;
    } else if (i == 0 && p == 0xffff) {
        mem::free_checked(reinterpret_cast<void*>(uintptr_t(u32(word(g_006d3148, 0)))));
        word(g_006d3148, 4) = 0;
        word(g_006d3148, 0) = 0;
    }
}
// @gow1 001ef890
void data_static_init_001ef890() { init_001ef7c4(1, 0xffff); }
// @gow1 001ef880
void data_static_term_001ef880() { init_001ef7c4(0, 0xffff); }

// P25 (0x6d2120): a list of pool-allocated nodes, returned to the pool at exit
// @gow1 001dd264 @gow2 002d5fd8
static void init_001dd264(int i, int p) {
    if (i == 1) {
        if (p == 0xffff) empty_list(g_006d2120);
    } else if (i == 0 && p == 0xffff) {
        free_pool_list(g_006d2120);
    }
}
// @gow1 001dd338 @gow2 002d60ac
void data_static_init_001dd338() { init_001dd264(1, 0xffff); }
// @gow1 001dd328 @gow2 002d609c
void data_static_term_001dd328() { init_001dd264(0, 0xffff); }

// P24 (0x6d16c8): fourteen stateless objects (a vtable pointer each, +0x3c..+0x70) and the table of
// pointers to them (+0x04..+0x38). The vtables are placeholders until their classes are decompiled.
// @gow1 001d6bd8 @gow2 002cfd94
static void init_001d6bd8(int i, int p) {
    if (i != 1 || p != 0xffff) return;
    u8* g = g_006d16c8;
    word(g, 0x3c) = addr_of(&engine::g_c30_fact_vt_7388);
    word(g, 0x40) = addr_of(&engine::g_c30_fact_vt_73b8);
    word(g, 0x44) = addr_of(&engine::g_c30_fact_vt_73f0);
    word(g, 0x48) = addr_of(&engine::g_c30_fact_vt_7428);
    word(g, 0x4c) = addr_of(&engine::g_c30_fact_vt_7460);
    word(g, 0x50) = addr_of(&engine::g_c30_fact_vt_7498);
    word(g, 0x54) = addr_of(&engine::g_c30_fact_vt_74f0);
    word(g, 0x58) = addr_of(&engine::g_c30_fact_vt_7528);
    word(g, 0x5c) = addr_of(&engine::g_c30_fact_vt_7560);
    word(g, 0x60) = addr_of(&engine::g_c30_fact_vt_7598);
    word(g, 0x64) = addr_of(&engine::g_c30_fact_vt_75d0);
    word(g, 0x68) = addr_of(&engine::g_c30_fact_vt_75e8);
    word(g, 0x6c) = addr_of(&engine::g_c30_fact_vt_7600);
    word(g, 0x70) = addr_of(&engine::g_c30_fact_vt_7618);
    word(g, 0x04) = u32(uintptr_t(g + 0x3c));
    word(g, 0x08) = u32(uintptr_t(g + 0x48));
    word(g, 0x0c) = u32(uintptr_t(g + 0x4c));
    word(g, 0x10) = u32(uintptr_t(g + 0x40));
    word(g, 0x14) = u32(uintptr_t(g + 0x44));
    word(g, 0x18) = u32(uintptr_t(g + 0x50));
    word(g, 0x1c) = u32(uintptr_t(g + 0x54));
    word(g, 0x20) = u32(uintptr_t(g + 0x58));
    word(g, 0x24) = u32(uintptr_t(g + 0x5c));
    word(g, 0x28) = u32(uintptr_t(g + 0x60));
    word(g, 0x2c) = u32(uintptr_t(g + 0x70));
    word(g, 0x30) = u32(uintptr_t(g + 0x64));
    word(g, 0x34) = u32(uintptr_t(g + 0x68));
    word(g, 0x38) = u32(uintptr_t(g + 0x6c));
}
// @gow1 001d6d74 @gow2 002cff30
void data_static_init_001d6d74() { init_001d6bd8(1, 0xffff); }

// P23 (0x6d0430): two display-mode records of 0x34 bytes (+0x04, +0x38): sizes 0x200/0x1c0/0x200/0x1a0,
// colours 0x141414ff / 0x80808080, aspect 4:3
// @gow1 001be02c
static void init_001be02c(int i, int p) {
    if (i != 1 || p != 0xffff) return;
    static const u32 a[13] = {3, 0x200, 0x1c0, 0x200, 0x1a0, 1, 0, 0x31, 2, 0, 0x141414ff, 0x80808080, 0};
    static const u32 b[13] = {1, 0x280, 0x1c0, 0x200, 0x1a0, 1, 0, 0x31, 0x50, 1, 0x141414ff, 0x80808080, 0};
    for (u32 k = 0; k < 12; ++k) {
        word(g_006d0430, 0x04 + 4 * k) = a[k];
        word(g_006d0430, 0x38 + 4 * k) = b[k];
    }
    real(g_006d0430, 0x34) = 1.33333337f;   // TOC 0x50078c
    real(g_006d0430, 0x68) = 1.33333337f;
}
// @gow1 001be148
void data_static_init_001be148() { init_001be02c(1, 0xffff); }
// P22 (0x6cffa0): a 16-entry array of words on the heap (+4 data, +8 capacity, +0xc capacity)
// @gow1 001b6b44
static void init_001b6b44(int i, int p) {
    if (i == 1) {
        if (p != 0xffff) return;
        void* data = mem::alloc(0x40);   // operator new copy 0x16dfe4
        word(g_006cffa0, 4) = u32(uintptr_t(data));
        word(g_006cffa0, 8) = 0x10;
        word(g_006cffa0, 0xc) = 0x10;
    } else if (i == 0 && p == 0xffff) {
        if (u32 data = word(g_006cffa0, 4)) mem::free_checked(reinterpret_cast<void*>(uintptr_t(data)));
    }
}
// @gow1 001b6be4
void data_static_init_001b6be4() { init_001b6b44(1, 0xffff); }
// @gow1 001b6bd4
void data_static_term_001b6bd4() { init_001b6b44(0, 0xffff); }
// P22 (0x6cfe0c): an empty list (+0x178) and a header word pair (+0x180)
// @gow1 001b27ec  header = (kind << 16) | 0x18, count 0
static void header_init(u8* h, u32 kind) {
    word(h, 4) = 0;
    word(h, 0) = (kind << 16) | 0x18;
}
// @gow1 001b3a08
static void init_001b3a08(int i, int p) {
    if (i != 1 || p != 0xffff) return;
    empty_list(g_006cfe0c + 0x178);
    header_init(g_006cfe0c + 0x180, 1);
}
// @gow1 001b3a3c
void data_static_init_001b3a3c() { init_001b3a08(1, 0xffff); }
// P20 (0x6a0fe4, the viewport list): a list of pool nodes
// @gow1 0018ac88
static void init_0018ac88(int i, int p) {
    if (i == 1) {
        if (p == 0xffff) empty_list(g_006a0fe4);
    } else if (i == 0 && p == 0xffff) {
        free_pool_list(g_006a0fe4);
    }
}
// @gow1 0018ad78
void data_static_init_0018ad78() { init_0018ac88(1, 0xffff); }
// @gow1 0018ad68
void data_static_term_0018ad68() { init_0018ac88(0, 0xffff); }

// P20 (0x69e7e8 + 0x18): a buffer object (vtables 0x4d22d0 / 0x4d22e8 / 0x4d22f8 are placeholders until the
// class is decompiled): +4..+0x10 zero, +0xc the heap current at construction; the destructor frees +8
// @gow1 00181f40
static void init_00181f40(int i, int p) {
    u8* o = g_0069e7e8 + 0x18;
    if (i == 1) {
        if (p != 0xffff) return;
        mem::Heap* heap = mem::heap_current();
        word(o, 0xc) = u32(uintptr_t(heap));
        word(o, 0x14) = 0;
        word(o, 0) = addr_of(&engine::g_class8_array_vt);
        word(o, 8) = 0;
        word(o, 4) = 0;
        word(o, 0x10) = 0;
    } else if (i == 0 && p == 0xffff) {
        word(o, 0) = addr_of(&engine::g_class8_array_vt);
        word(o, 0) = addr_of(&engine::g_class8_array_base_vt);
        if (u32 data = word(o, 8)) mem::free_checked(reinterpret_cast<void*>(uintptr_t(data)));
        word(o, 0) = addr_of(&engine::g_class8_array_root_vt);
    }
}
// @gow1 00182014
void data_static_init_00182014() { init_00181f40(1, 0xffff); }
// @gow1 00182004
void data_static_term_00182004() { init_00181f40(0, 0xffff); }
// P13 (0x563758): two flag bytes and a half-word set to 1, one half-word cleared
// @gow1 00116dd0 @gow2 0020e214
static void init_00116dd0(int i, int p) {
    if (i != 1 || p != 0xffff) return;
    half(g_00563758, 2) = 0;
    half(g_00563758, 4) = u16(i);
    g_00563758[0] = u8(i);
    g_00563758[1] = u8(i);
}
// @gow1 00116e04 @gow2 0020e248
void data_static_init_00116e04() { init_00116dd0(1, 0xffff); }
// P02 (0x562688): an identity 3x4 matrix (rows of four floats, w = 0)
// @gow1 000ff590 @gow2 0018faf8
static void init_000ff590(int i, int p) {
    if (i != 1 || p != 0xffff) return;
    for (u32 off = 0; off < 0x30; off += 4) word(g_00562688, off) = 0;
    real(g_00562688, 0x00) = 1.0f;
    real(g_00562688, 0x10) = 1.0f;
    real(g_00562688, 0x20) = 1.0f;
}
// @gow1 000ff5e8 @gow2 0018fb50
void data_static_init_000ff5e8() { init_000ff590(1, 0xffff); }
// P02 (0x5624c8): three 0x2c-byte records of {mode, value pairs}
// @gow1 000fa5a8
static void init_000fa5a8(int i, int p) {
    if (i != 1 || p != 0xffff) return;
    for (u8* r = g_005624c8; r != g_005624c8 + 3 * 0x2c; r += 0x2c) {
        word(r, 0x00) = 2;    real(r, 0x04) = 5.0f; real(r, 0x08) = 1.0f; real(r, 0x0c) = 0.5f;
        word(r, 0x10) = 1;    word(r, 0x14) = 3;    real(r, 0x18) = 0.8f; real(r, 0x1c) = 5.0f;
        word(r, 0x20) = 3;    real(r, 0x24) = 0.8f; real(r, 0x28) = 5.0f;
    }
}
// @gow1 000fa63c
void data_static_init_000fa63c() { init_000fa5a8(1, 0xffff); }
// P02 (0x5624a4): three handles from functions that return 0 in the retail build (stubbed-out debug
// services)
// @gow1 000f840c
u32 debug_handle_a() { return 0; }
// @gow1 000f8414
u32 debug_handle_b() { return 0; }
// @gow1 000f8580
u32 debug_handle_c() { return 0; }
// @gow1 000f85a0
static void init_000f85a0(int i, int p) {
    if (i != 1 || p != 0xffff) return;
    word(g_005624a4, 0) = debug_handle_a();
    word(g_005624a4, 4) = debug_handle_b();
    word(g_005624a4, 8) = debug_handle_c();
}
// @gow1 000f860c @gow2-open 00142b94
void data_static_init_000f860c() { init_000f85a0(1, 0xffff); }
// P02 (0x5622d0): three 0x20-byte parameter records, then six 0x3c-byte slots marked empty
// @gow1 000f6c74
static void init_000f6c74(int i, int p) {
    if (i != 1 || p != 0xffff) return;
    u8* r = g_005622d0;
    for (; r != g_005622d0 + 0x60; r += 0x20) {
        word(r, 0x00) = 6;     real(r, 0x04) = 5.0f;  real(r, 0x08) = 30.0f; real(r, 0x0c) = 20.0f;
        real(r, 0x10) = 4.0f;  real(r, 0x14) = 15.0f; real(r, 0x18) = 20.0f; real(r, 0x1c) = 10.0f;
    }
    // the six raise-the-dead slots (0x3c bytes each) follow at 0x562330
    for (magic::RaiseDeadSlot& slot : magic::g_raise_dead_slots) slot.guy = nullptr;
}
// @gow1 000f6d10
void data_static_init_000f6d10() { init_000f6c74(1, 0xffff); }
}  // namespace gowc::boot
