// SuperMedo God of War Collection PC - decompiled GOW2: static initializers that give a few globals their first
// values, where GOW2's differ from GOW1's (src/gow1/boot/data_static_init.cpp). Each unit's
// __static_initialization_and_destruction_0(initialize, priority) and its .ctors / .dtors wrappers; the globals get
// proper types when their units are decompiled.
#include "gowc/types.h"
#include "gow1/platform/media.h"
#include "gow1/platform/pad_state.h"
#include "engine/mem/heap.h"
#include "gow1/engine/name_hash.h"
#include "gow1/engine/rb_tree.h"
#include "gow2/engine/dyna_desc.h"

extern "C" {
extern gowc::u8 g_00822910[0x44];    // P23 the level stacks (GOW1 0x6d0c40)
extern gowc::u8 g_008226f0[0x8c];    // P23 a File (+0x64) and its read state (GOW2 only)
extern gowc::u8 g_00822544[];   // (no size: at 0x82253c + 8, not 16-byte aligned) P23 the two pads (GOW1 0x6d074c + 8)
// the pads' whole block (media::Pads, GOW1 g_006d074c): declared so the pads' names (g_00822544, g_008225c0, ..)
// share its storage with the pad update's (src/engine/platform/pads.cpp)
extern gowc::u8 g_0082253c[0x108];
extern gowc::u8 g_00822428[0x6c];    // P23 the display-mode records (GOW1 0x6d0430)
extern gowc::u8 g_00821ea4[0x108];   // P22 the dyna descriptors: a count byte, 64 entries (+4), a tree root (+0x104)
extern gowc::u8 g_00821e80[0x24];    // P22 a 16-word array (+4) and its dyna descriptor (+0x10), two trees (+0x1c)
extern gowc::u8 g_00821cd4[0xb8];    // P22 an empty list (+0xa8) and a header (+0xb0) (GOW1 0x6cfe0c + 0x178)
extern gowc::u8 g_007f3fe8[4];       // P21 a word cleared
extern gowc::u8 g_007eec70[0x94];    // P21 an empty list at +0x8c
extern gowc::u8 g_007f2e3c[8];       // P20 the viewport list (GOW1 0x6a0fe4)
extern gowc::u8 g_007f0e38[0x3c];    // P20 a buffer object at +0x24 (GOW1 0x69e7e8 + 0x18)
extern gowc::u8 g_007f0794[0x14];    // P18 a byte flag at +0x10 (GOW1 0x69e1b4 keeps a word)
}

namespace gowc::engine {
struct HeapArrayVt;
// the class 8 array's vtables: the class, its base, the root (0x511fa8 / 0x511fc0 / 0x511fd0;
// src/engine/engine/heap_arrays.cpp, src/gow1/engine/model_record.cpp)
extern const HeapArrayVt g_class8_array_vt, g_class8_array_base_vt, g_class8_array_root_vt;
}  // namespace gowc::engine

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
u32 addr(const void* p) { return u32(uintptr_t(p)); }
}  // namespace

// P23 (0x822910): GOW1 sets two words (frame / heap stack tops) to -1; GOW2 keeps one byte flag at +0x40
// @gow2 002baae8
static void init_002baae8(int i, int p) {
    if (i != 1 || p != 0xffff) return;
    g_00822910[0x40] = 0xff;
}
// @gow2 002bab10
void data_static_init_002bab10() { init_002baae8(1, 0xffff); }

// P23 (0x8226f0): a media File at +0x64, then its state: two "none" halves (+0x7c, +0x7e), a word (+0x80) and
// 24 flag bytes (+0x84..+0x9b) cleared; the File is destroyed again at exit
// @gow2 002b97d4
static void init_002b97d4(int i, int p) {
    u8* b = g_008226f0;
    if (i == 1) {
        if (p != 0xffff) return;
        media::file_construct(reinterpret_cast<media::File*>(b + 0x64));
        half(b, 0x7e) = 0xffff;
        word(b, 0x80) = 0;
        b[0x84 + 0x17] = 0;
        for (u32 k = 0; k < 0x17; ++k) b[0x84 + k] = 0;
        half(b, 0x7c) = 0xffff;
    } else if (i == 0 && p == 0xffff) {
        media::file_destruct(reinterpret_cast<media::File*>(b + 0x64));
    }
}
// @gow2 002b98f4
void data_static_init_002b98f4() { init_002b97d4(1, 0xffff); }
// @gow2 002b98e4
void data_static_term_002b98e4() { init_002b97d4(0, 0xffff); }

// P23 (0x822544): both pads reset (GOW1 0x1c0870; GOW2 keeps the pads at the block's start)
// @gow2 002b5240
static void pads_init_002b5240(int i, int p) {
    if (i != 1 || p != 0xffff) return;
    auto* pads = reinterpret_cast<media::PadState*>(g_0082253c + 8);
    for (u32 k = 0; k < 2; ++k) media::pad_reset(&pads[k]);
}
// @gow2 002b52b8
void pads_static_init_002b52b8() { pads_init_002b5240(1, 0xffff); }

// P23 (0x822428): the two display-mode records (GOW1 0x1be02c; GOW2's heights are 0x1c0 where GOW1 has 0x1a0)
// @gow2 002b2b3c
static void init_002b2b3c(int i, int p) {
    if (i != 1 || p != 0xffff) return;
    static const u32 a[12] = {3, 0x200, 0x1c0, 0x200, 0x1c0, 1, 0, 0x31, 2, 0, 0x141414ff, 0x80808080};
    static const u32 b[12] = {1, 0x280, 0x1c0, 0x200, 0x1c0, 1, 0, 0x31, 0x50, 1, 0x141414ff, 0x80808080};
    for (u32 k = 0; k < 12; ++k) {
        word(g_00822428, 0x04 + 4 * k) = a[k];
        word(g_00822428, 0x38 + 4 * k) = b[k];
    }
    real(g_00822428, 0x34) = 1.33333337f;   // TOC 0x53fc70
    real(g_00822428, 0x68) = 1.33333337f;
}
// @gow2 002b2c54
void data_static_init_002b2c54() { init_002b2b3c(1, 0xffff); }
// @gow2 002b2c44
void data_static_term_002b2c44() { init_002b2b3c(0, 0xffff); }

// P22 (0x821ea4 + 0x104): a tree of the dyna descriptors, emptied at start and freed at exit
// @gow2 002ab130
static void init_002ab130(int i, int p) {
    auto* root = reinterpret_cast<bep<engine::RbNode>*>(g_00821ea4 + 0x104);
    if (i == 1) {
        if (p == 0xffff) word(g_00821ea4, 0x104) = 0;
    } else if (i == 0 && p == 0xffff) {
        if (u32 n = word(g_00821ea4, 0x104)) engine::rb_free_subtree(root, ptr<engine::RbNode>(n));
    }
}
// @gow2 002ab1cc
void data_static_init_002ab1cc() { init_002ab130(1, 0xffff); }
// @gow2 002ab1bc
void data_static_term_002ab1bc() { init_002ab130(0, 0xffff); }

// P22 (0x821e80): a 16-word array on the heap (+4 data, +8 / +0xc capacity) as in GOW1 0x1b6b44, plus a
// "stdDynaStringNode" descriptor (+0x10, 8-byte elements); at exit two trees (+0x20, +0x1c) and the array are freed
// @gow2 002aabf0
static void init_002aabf0(int i, int p) {
    u8* o = g_00821e80;
    if (i == 1) {
        if (p != 0xffff) return;
        void* data = mem::alloc(0x40);
        word(o, 4) = addr(data);
        word(o, 8) = 0x10;
        word(o, 0xc) = 0x10;
        engine::dyna_desc_init(o + 0x10, engine::name_hash("stdDynaStringNode", 0), 8, 4);
    } else if (i == 0 && p == 0xffff) {
        if (u32 n = word(o, 0x20)) engine::rb_free_subtree(reinterpret_cast<bep<engine::RbNode>*>(o + 0x20), ptr<engine::RbNode>(n));
        if (u32 n = word(o, 0x1c)) engine::rb_free_subtree(reinterpret_cast<bep<engine::RbNode>*>(o + 0x1c), ptr<engine::RbNode>(n));
        if (u32 data = word(o, 4)) mem::free_checked(ptr<void>(data));
    }
}
// @gow2 002aace8
void data_static_init_002aace8() { init_002aabf0(1, 0xffff); }
// @gow2 002aacd8
void data_static_term_002aacd8() { init_002aabf0(0, 0xffff); }

// header = (kind << 16) | 0x15, count 0 (GOW1 0x1b27ec has 0x18)
// @gow2 002a6584
static void header_init_002a6584(u8* h, u32 kind) {
    word(h, 4) = 0;
    word(h, 0) = (kind << 16) | 0x15;
}
// P22 (0x821cd4): an empty list (+0xa8) and a header (+0xb0) (GOW1 0x1b3a08)
// @gow2 002a6858
static void init_002a6858(int i, int p) {
    if (i != 1 || p != 0xffff) return;
    empty_list(g_00821cd4 + 0xa8);
    header_init_002a6584(g_00821cd4 + 0xb0, 1);
}
// @gow2 002a688c
void data_static_init_002a688c() { init_002a6858(1, 0xffff); }

// P21 (0x7f3fe8)
// @gow2 0028e070
static void init_0028e070(int i, int p) {
    if (i == 1 && p == 0xffff) word(g_007f3fe8, 0) = 0;
}
// @gow2 0028e098
void data_static_init_0028e098() { init_0028e070(1, 0xffff); }

// P20 (0x7f2e3c, the viewport list): a list of nodes of the 12-byte pool, as GOW1 0x18ac88
// @gow2 0027f574
static void init_0027f574(int i, int p) {
    u8* head = g_007f2e3c;
    if (i == 1) {
        if (p == 0xffff) empty_list(head);
    } else if (i == 0 && p == 0xffff) {
        const u32 self = addr(head);
        for (u32 n = word(head, 0); n != self;) {
            const u32 next = *ptr<be<u32>>(n);
            mem::pool_free(mem::g_heaps.pool_12, ptr<void>(n));
            n = next;
        }
        empty_list(head);
    }
}
// @gow2 0027f648
void data_static_init_0027f648() { init_0027f574(1, 0xffff); }
// @gow2 0027f638
void data_static_term_0027f638() { init_0027f574(0, 0xffff); }

// P20 (0x7f0e38 + 0x24): a buffer object, as GOW1 0x181f40 (+0x30 the heap current at construction; the
// destructor frees +8)
// @gow2 002775a0
static void init_002775a0(int i, int p) {
    u8* o = g_007f0e38 + 0x24;
    if (i == 1) {
        if (p != 0xffff) return;
        mem::Heap* heap = mem::heap_current();
        word(g_007f0e38, 0x30) = addr(heap);
        word(g_007f0e38, 0x38) = 0;
        word(o, 0) = addr(&engine::g_class8_array_vt);
        word(o, 8) = 0;
        word(o, 4) = 0;
        word(o, 0x10) = 0;
    } else if (i == 0 && p == 0xffff) {
        word(o, 0) = addr(&engine::g_class8_array_vt);
        word(o, 0) = addr(&engine::g_class8_array_base_vt);
        if (u32 data = word(o, 8)) mem::free_checked(ptr<void>(data));
        word(o, 0) = addr(&engine::g_class8_array_root_vt);
    }
}
// @gow2 00277674
void data_static_init_00277674() { init_002775a0(1, 0xffff); }
// @gow2 00277664
void data_static_term_00277664() { init_002775a0(0, 0xffff); }

// P18 (0x7f0794): GOW1 0x16ffd0 sets a word at +0x10 to -1; GOW2 a byte
// @gow2 00265d04
static void init_00265d04(int i, int p) {
    if (i == 1 && p == 0xffff) g_007f0794[0x10] = 0xff;
}
// @gow2 00265d2c
void data_static_init_00265d2c() { init_00265d04(1, 0xffff); }

// P21 (0x7eecfc): an empty list
// @gow2 00252258
static void init_00252258(int i, int p) {
    if (i == 1 && p == 0xffff) gow2::empty_list(g_007eec70 + 0x8c);
}
// @gow2 00252284
void data_static_init_00252284() { init_00252258(1, 0xffff); }

}  // namespace gowc::boot

namespace gowc::engine {

namespace {
be<u32>& boot_word(u8* base, u32 off) { return *reinterpret_cast<be<u32>*>(base + off); }
}  // namespace

// a dyna descriptor: name hash, element size rounded up to the alignment, the alignment, two zero words;
// added to the list at 0x821ea4 (count byte, then the entries)
// @gow2 002ab1dc @gow2 002ab0d8
void dyna_desc_init(u8* d, u32 hash, u32 size, u32 align) {
    boot_word(d, 0) = hash;
    boot_word(d, 0x10) = 0;
    boot_word(d, 0xc) = 0;
    boot_word(d, 8) = align;
    boot_word(d, 4) = size + (align - size % align) % align;
    const u8 n = g_00821ea4[0];
    g_00821ea4[0] = u8(n + 1);
    boot_word(g_00821ea4, 4 + 4 * n) = u32(uintptr_t(d));
}

}  // namespace gowc::engine
