// SuperMedo God of War Collection PC - decompiled GOW2: small engine helpers between 0x250000 and 0x430000: array element addresses, the sound settings' small setters, a sound object's mode, a 16-bit field
// packer and a few ring / flag walks.
#include "gowc/types.h"
#include "engine/mem/heap.h"
#include "gow1/engine/object.h"

extern "C" {
extern gowc::u8 g_00821cd4[0xb8];   // the sound settings (GOW1 0x6cfe0c + 0x178; data_static_init.cpp)
extern gowc::u8 g_007f0794[0x14];   // four contexts and the current one's index (s8 at +0x10)
extern gowc::u8 g_00821ea4[0x108];   // the dyna descriptors: +0x104 the tree root (data_static_init.cpp)
extern gowc::u8 g_006ba030[];        // the "fxBoneData" dyna descriptor
}
namespace gowc::render { void gs_reg_cache_flush_c13(u32 cache, u32 eop); }   // 0x265d3c (gs_reg_cache_c13.cpp)

namespace gowc::engine {
f32 obj_time_rate2(ObjHdr* o, s32 group);              // 0x24be88 (class3_track2.cpp)
mem::Pool* dyna_pool_find(u8* desc, mem::Heap* heap);  // 0x2abbb8 (dyna_pool.cpp)
void dyna_descs_reset_c12(u32 node);                   // 0x2ab654 (engine_c12.cpp)
namespace {
u32 word(const void* p, u32 off) { return *reinterpret_cast<const be<u32>*>(static_cast<const u8*>(p) + off); }
void set_word(void* p, u32 off, u32 v) { *reinterpret_cast<be<u32>*>(static_cast<u8*>(p) + off) = v; }
be<u16>& half(void* p, u32 off) { return *reinterpret_cast<be<u16>*>(static_cast<u8*>(p) + off); }
}  // namespace

// @gow2 002a64e0  the address of entry `i` (8 bytes each) of the table at +0x30
u32 entry8_at_30_c6(const u8* o, u32 i) { return word(o, 0x30) + i * 8; }
// @gow2 0025732c  word `i` of the array at +0x58 set
void array58_set_c6(const u8* o, u32 i, u32 v) { *ptr<be<u32>>(word(o, 0x58) + i * 4) = v; }
// @gow2 00282dc0  the address of record `i` (0xd0 bytes each) in the list at +4 of the object at +0xdc (called twice
// from 0x28628c)
u32 record_d0_at_c6(const u8* o, u32 i) { return word(ptr<u8>(word(o, 0xdc)), 4) + i * 0xd0; }

// @gow2 002a36dc  the 16-bit half `k` (0 low, 1 high) of +0x9c set to `v`
void half_9c_set_c6(u8* o, u32 v, u32 k) {
    const u32 sh = k * 16;
    set_word(o, 0x9c, (word(o, 0x9c) & (0xffff0000u >> sh)) | (v << sh));
}

// @gow2 002a361c  a sound object's mode (+0x94); set again to the same non-zero mode it restarts (+0xcc cleared)
// (called from the act sound modes 0x1e148 / 0x1eac0)
void sound_obj_set_mode_c6(u8* o, u32 mode) {
    if (word(o, 0x94) == mode && mode != 0) half(o, 0xcc) = 0;
    set_word(o, 0x94, mode);
}

// @gow2 002ba9c8  how many of the 16 words from +0x50 are set before the first empty one
u32 slots50_count_c6(const u8* o) {
    u32 n = 0;
    for (u32 i = 0; i < 16; ++i) {
        if (word(o, 0x50 + 4 * i) == 0) break;
        ++n;
    }
    return n;
}

// @gow2 002caf7c  +0xda and +0xdc set to -1, +0xde to the halfword +8 of the block the self-relative offset at +0x44
// points to (block 0: address 8, as the PS3 code reads)
void reset_da_c6(u8* o) {
    half(o, 0xda) = 0xffff;
    half(o, 0xdc) = 0xffff;
    const u32 at = addr_of(o) + 0x44;
    const u32 off = word(o, 0x44);
    const u32 blk = off ? at + off : 0;
    half(o, 0xde) = u16(*ptr<be<u16>>(blk + 8));
}

// @gow2 002781ec  the flags at +0xc: with `on`, each set bit of 0x40000055 also sets the bit above it; without, the
// bits 0x800000aa are cleared
void flags_c_pair_c6(u8* o, u32 v, u32 on) {
    if (on)
        set_word(o, 0xc, v | ((v & 0x40000055u) << 1));
    else
        set_word(o, 0xc, v & 0x7fffff55u);
}

// @gow2 002a4bc0  bit 0x4000 set in +0xba and in the flags (+8) of every node on the ring at +0x70
void ring70_mark_c6(u8* o) {
    half(o, 0xba) = u16(half(o, 0xba) | 0x4000);
    const u32 head = addr_of(o) + 0x70;
    for (u32 n = word(o, 0x70); n != head;) {
        u8* node = ptr<u8>(n);
        n = word(node, 0);
        half(node, 8) = u16(half(node, 8) | 0x4000);
    }
}

// @gow2 002ba980  whether `v` is among the 16 words from +0x50 before the first empty one
u32 slots50_has_c6(const u8* o, u32 v) {
    for (u32 i = 0; i < 16; ++i) {
        const u32 w = word(o, 0x50 + 4 * i);
        if (w == 0) return 0;
        if (w == v) return 1;
    }
    return 0;
}

// @gow2 0024bf1c  an object's definition name: its own definition's (+0x1c, the name at +8) for kind 1 (+2), else
// its parent's (+0x18), "NULL" without one
const char* obj_def_name_c6(const u8* o) {
    if (*reinterpret_cast<const be<u16>*>(o + 2) == 1) return ptr<const char>(word(o, 0x1c) + 8);
    const u32 parent = word(o, 0x18);
    if (!parent) return "NULL";
    return ptr<const char>(word(ptr<u8>(parent), 0x1c) + 8);
}

// @gow2 002ab840  the dyna descriptors' tree freed (0x2ab654) and emptied
void dyna_tree_free_c6() {
    if (const u32 root = word(g_00821ea4, 0x104)) dyna_descs_reset_c12(root);
    set_word(g_00821ea4, 0x104, 0);
}

// @gow2 00238088  an "fxBoneData" record from the pool of the level's heap (+0x9c); null without that pool
// (called from game_bone_data_for2 0xde7c4)
void* bone_data_alloc_c6(const u8* level) {
    mem::Pool* p = dyna_pool_find(g_006ba030, ptr<mem::Heap>(word(level, 0x9c)));
    return p ? mem::pool_alloc(p) : nullptr;
}

// @gow2 00227620  a channel's rate (+0x2c of the object at +0x24's +0x14) times that object's time factor for its
// group (+0x2a)
f32 channel_rate_scaled_c6(const u8* ch) {
    u8* o = ptr<u8>(word(ptr<u8>(word(ch, 0x24)), 0x14));
    const f32 rate = f32(*reinterpret_cast<const be<f32>*>(o + 0x2c));
    const s32 group = s16(u16(*reinterpret_cast<const be<u16>*>(o + 0x2a)));
    return rate * obj_time_rate2(reinterpret_cast<ObjHdr*>(o), group);
}

// ---- the sound settings
// @gow2 00428c38  +0x9c cleared, +0xa0 set (called from the sound set's update 0x2a94fc)
void sound_settings_set_a0_c6(u32 v) {
    set_word(g_00821cd4, 0x9c, 0);
    set_word(g_00821cd4, 0xa0, v);
}
// @gow2 002a66a8  the float at +0x44 as an integer (truncated; called from 0x2a66c8 and 0x2a94fc)
s32 sound_settings_44_c6() { return s32(f32(*reinterpret_cast<const be<f32>*>(g_00821cd4 + 0x44))); }
// @gow2 002a67f4  float `i` from +8 set to `v`
void sound_settings_float_set_c6(s32 i, s32 v) {
    *reinterpret_cast<be<f32>*>(g_00821cd4 + 8 + 4 * i) = f32(f64(s64(v)));
}

// @gow2 0026630c  the current context (g_007f0794[index at +0x10]) run with `arg` when its two counters (+0x630,
// +0x638) add up to something
void context_run_c6(u32 arg) {
    const s32 idx = s8(g_007f0794[0x10]);
    const u32 ctx = word(g_007f0794, u32(idx * 4));
    const u8* c = ptr<u8>(ctx);
    const u64 a = *reinterpret_cast<const be<u64>*>(c + 0x630);
    const u64 b = *reinterpret_cast<const be<u64>*>(c + 0x638);
    if (a + b == 0) return;
    render::gs_reg_cache_flush_c13(ctx, arg);
}

}  // namespace gowc::engine
