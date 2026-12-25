// SuperMedo God of War Collection PC - decompiled GOW2: the flash server's record load (class 0x1b slot 0x28), the
// FLP movie reader (GOW1 src/gow1/engine/flash_movie.cpp flp_record_load 0x182530 / flp_parse 0x17f870's shape).
// GOW2's FLP graph keeps the same element kinds as GOW1's, but every structure has its pointers first, then its
// counts and fields (GOW1 had counts first), and some elements grew a field. The leaf readers are shared
// (src/engine/engine/flp_io.cpp). After reading, "FLP_ShellA" / "FLP_HUDA" get their layout and action patches,
// then the name lists are bound to the "go<name>" object's type-7 entries (by index).
#include <cstring>
#include <initializer_list>
#include <string>

#include "engine/engine/flp_io.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/level_file.h"
#include "gow1/engine/object.h"
#include "gow1/mem/heap.h"

extern "C" {
// the flash state (GOW1 0x69e7e8's struct, 8 bytes earlier): +0 the bound list's head node, +8 the zero bytes the
// reader writes as padding, +0x18 the FLP_HUDA count
extern gowc::u8 g_007f0e38[0x3c];
}

namespace gowc::xml {
struct File;
}
namespace gowc::ps3std {   // src/sdk/ps3std/libc_stdio.cpp
s32 fseek_f(xml::File* f, s32 offset, s32 whence);         // @lib gow2 0036a870
s32 ftell_f(xml::File* f);                                  // @lib gow2 0036a8e4
u32 fwrite_f(const void* p, u32 size, u32 n, xml::File* f); // @lib gow2 0036a940
}  // namespace gowc::ps3std

namespace gowc::engine {

using namespace flp;

// a loaded GOW2 FLP movie (the record; +0 the object id)
struct FlpMovie2 {
    be<u32> magic;    // 0x00 0x1b when allocated
    bep<u8> p0;       // 0x04 n0 x 4      (load_c914)
    bep<u8> p1;       // 0x08 n1 x 8      name lists (flp_load_list2)
    bep<u8> p2;       // 0x0c n2 x 0x24   fonts (flp_load_font2)
    bep<u8> p3;       // 0x10 n3 x 0x1c   texts (flp_load_text2)
    bep<u8> p4;       // 0x14 n4 x 0x20   (load_cb1c)
    bep<u8> p5;       // 0x18 n5 x 0xc    (flp_load_e4f8_2)
    bep<u8> p6;       // 0x1c n6 x 0x18   clips (flp_load_clip2)
    bep<u8> p7;       // 0x20 one 0x18    the root clip
    bep<u8> p8;       // 0x24 n8 x 0x14   vertices (load_c010)
    bep<u8> p9;       // 0x28 n9 x 8      (load_c3b8)
    bep<u8> p10;      // 0x2c n10 bytes   (load_d3cc)
    be<u16> a, b, c, d;   // 0x30
    be<u32> n0;       // 0x38
    be<u32> n1;       // 0x3c
    be<u32> n2;       // 0x40
    be<u32> n3;       // 0x44
    be<u32> n4;       // 0x48
    be<u32> n5;       // 0x4c
    be<u32> n6;       // 0x50
    be<u16> n8;       // 0x54
    be<u16> n9;       // 0x56
    be<u16> n10;      // 0x58
    u8 _5a[2];
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(FlpMovie2, a, 0x30);
GOWC_OFFSET(FlpMovie2, n0, 0x38);
GOWC_OFFSET(FlpMovie2, n8, 0x54);
#pragma clang diagnostic pop
GOWC_SIZE(FlpMovie2, 0x5c);

u32 g_pc_flp_hud2 = 0;     // PC feature: address of loaded FLP_HUDA (flash_display2.cpp)
u32 g_pc_flp_shell2 = 0;   // PC feature: address of loaded FLP_ShellA (flash_display2.cpp)

namespace {

be<u32>& state_word(u32 off) { return *reinterpret_cast<be<u32>*>(g_007f0e38 + off); }

// @gow2 002729f0  (GOW1 align4 0x17d484; the padding bytes are g_007f0e38 + 8)
void align4_2(FlpIo* s, void* dest) {
    auto* f = static_cast<xml::File*>(s->file.get());
    const u32 pos = f ? u32(ps3std::ftell_f(f)) : u32(s->cursor.get() - s->base.get());
    const u32 skip = ((-pos) & 3u) + (dest ? 4u : 0u);
    if (f) {
        if (!u32(s->load)) ps3std::fwrite_f(g_007f0e38 + 8, skip, 1, f);
        else ps3std::fseek_f(f, s32(skip), 1);
    } else {
        s->cursor = s->cursor.get() + skip;
    }
    if (u32(s->load) && dest) wp(dest, nullptr);
}

// an array's storage: the cursor (in place) or a new block, stored in the slot (load); the slot's pointer (save)
u8* slot_bytes2(FlpIo* s, u32 n, void* slot) {
    if (!u32(s->load)) return rp(slot);
    u8* p = nullptr;
    if (n) p = s->file.get() ? static_cast<u8*>(mem::alloc(n)) : s->cursor.get();
    wp(slot, p);
    return p;
}

// n elements of `stride` bytes: padding, storage, then every element's phase 1, then every element's phase 0
template <class F>
void load_n2(FlpIo* s, u32 n, u32 stride, void* slot, F fn) {
    align4_2(s, nullptr);
    u8* p = slot_bytes2(s, n * stride, slot);
    for (s32 i = 0; i < s32(n); ++i) fn(s, 1, p + u32(i) * stride);
    for (s32 i = 0; i < s32(n); ++i) fn(s, 0, p + u32(i) * stride);
}

// @gow2 00272e3c  (GOW1 load_d8d8): +0 bytes, +4 u32 their count
void flp_load_bytes2(FlpIo* s, int phase, u8* o) {
    if (phase) {
        align4_2(s, o);
        io_u32(s, o + 4);
        return;
    }
    load_n2(s, ru32(o + 4), 1, o, load_d2bc);
}

// @gow2 00272ff8  (GOW1 load_da90): +0 byte blocks (8 each), +4 u16, +6 u16 their count, +8 u16
void flp_load_action2(FlpIo* s, int phase, u8* o) {
    if (phase) {
        align4_2(s, o);
        io_u16(s, o + 4);
        io_u16(s, o + 6);
        io_u16(s, o + 8);
        return;
    }
    load_n2(s, ru16(o + 6), 8, o, flp_load_bytes2);
}

// @gow2 00272b54  (GOW1 load_d5e4): +0 bytes, +4 u32 their count, +8 u32, +0xc u16
void flp_load_d5e4_2(FlpIo* s, int phase, u8* o) {
    if (phase) {
        align4_2(s, o);
        io_u32(s, o + 4);
        io_u32(s, o + 8);
        io_u16(s, o + 0xc);
        return;
    }
    load_n2(s, ru32(o + 4), 1, o, load_d2bc);
}

// @gow2 00273290  (GOW1 load_dd34): +0 frames (10 bytes each), +4 u16, +6 u16 their count
void flp_load_frames2(FlpIo* s, int phase, u8* o) {
    if (phase) {
        align4_2(s, o);
        io_u16(s, o + 4);
        io_u16(s, o + 6);
        return;
    }
    load_n2(s, ru16(o + 6), 10, o, load_c6a0);
}

// @gow2 002734cc  (GOW1 load_dfa4): +0 frame lists (8 each), +4 actions (0xc each), u16 +8, +0xa their count,
// +0xc the actions' count, +0xe, +0x10, +0x12, +0x14
void flp_load_clip2(FlpIo* s, int phase, u8* o) {
    if (phase) {
        align4_2(s, o);
        align4_2(s, o + 4);
        io_u16(s, o + 8);
        io_u16(s, o + 0xa);
        io_u16(s, o + 0xc);
        io_u16(s, o + 0xe);
        io_u16(s, o + 0x10);
        io_u16(s, o + 0x12);
        io_u16(s, o + 0x14);
        return;
    }
    load_n2(s, ru16(o + 0xa), 8, o, flp_load_frames2);
    load_n2(s, ru16(o + 0xc), 0xc, o + 4, flp_load_action2);
}

// @gow2 00273a2c  (GOW1 load_e4f8): +0 one clip (0x18), +4 entries (0x10 each), +8 u16 their count
void flp_load_e4f8_2(FlpIo* s, int phase, u8* o) {
    if (phase) {
        align4_2(s, o);
        align4_2(s, o + 4);
        io_u16(s, o + 8);
        return;
    }
    align4_2(s, nullptr);
    if (u32(s->load)) slot_bytes2(s, 0x18, o);
    flp_load_clip2(s, 1, rp(o));
    flp_load_clip2(s, 0, rp(o));
    load_n2(s, ru16(o + 8), 0x10, o + 4, flp_load_d5e4_2);
}

// @gow2 002741bc  (GOW1 load_eddc): a name list: +0 entries (8 each: u32, u32 index), +4 u16, +6 u16 their count
void flp_load_list2(FlpIo* s, int phase, u8* o) {
    if (phase) {
        align4_2(s, o);
        io_u16(s, o + 4);
        io_u16(s, o + 6);
        return;
    }
    load_n2(s, ru16(o + 6), 8, o, load_be3c);
}

// @gow2 00273c84  (GOW1 load_e750): +0 bytes, u32 +4 +8 +0xc +0x10, u16 +0x14 +0x16, +0x18 u32 the bytes' count
void flp_load_text2(FlpIo* s, int phase, u8* o) {
    if (phase) {
        align4_2(s, o);
        io_u32(s, o + 4);
        io_u32(s, o + 8);
        io_u32(s, o + 0xc);
        io_u32(s, o + 0x10);
        io_u16(s, o + 0x14);
        io_u16(s, o + 0x16);
        io_u32(s, o + 0x18);
        return;
    }
    load_n2(s, ru32(o + 0x18), 1, o, load_d2bc);
}

// @gow2 002743e0  (GOW1 load_f034): a font: +0 / +4 name lists (flags 2 / 4), +8 u16 per glyph, +0xc the u16 code
// table (flags 1: 0x100 entries), +0x10 u32 the glyph count, +0x14 u32, u16 +0x18 +0x1a +0x1c +0x1e, +0x20 the flags
void flp_load_font2(FlpIo* s, int phase, u8* o) {
    if (phase) {
        align4_2(s, o);
        align4_2(s, o + 4);
        align4_2(s, o + 8);
        align4_2(s, o + 0xc);
        io_u32(s, o + 0x10);
        io_u32(s, o + 0x14);
        io_u16(s, o + 0x18);
        io_u16(s, o + 0x1a);
        io_u16(s, o + 0x1c);
        io_u16(s, o + 0x1e);
        io_u16(s, o + 0x20);
        return;
    }
    const u16 flags = ru16(o + 0x20);
    if (flags & 2) load_n2(s, ru32(o + 0x10), 8, o, flp_load_list2);
    if (flags & 4) load_n2(s, ru32(o + 0x10), 8, o + 4, flp_load_list2);
    load_n2(s, ru32(o + 0x10), 2, o + 8, load_c5b8);
    if (ru16(o + 0x20) & 1) load_n2(s, 0x100, 2, o + 0xc, load_ca34);
    else load_n2(s, ru32(o + 0x10), 2, o + 0xc, load_ca34);
}

// @gow2 00274c48  (GOW1 flp_parse 0x17f870)
void flp_parse2(FlpIo* s, FlpMovie2** out) {
    FlpMovie2* m;
    if (u32(s->load)) {
        if (!s->file.get()) m = reinterpret_cast<FlpMovie2*>(s->cursor.get());
        else {
            m = static_cast<FlpMovie2*>(mem::alloc(0x5c));
            m->magic = 0x1b;
        }
        *out = m;
    } else {
        m = *out;
    }
    // the id word goes through a copy and is not byte-swapped (GOW1 swaps it): in place it stays as it is
    u32 word;
    std::memcpy(&word, m, 4);
    xfer(s, &word, 4);
    if (u32(s->load)) std::memcpy(m, &word, 4);
    align4_2(s, &m->p0);
    align4_2(s, &m->p1);
    align4_2(s, &m->p2);
    align4_2(s, &m->p3);
    align4_2(s, &m->p4);
    align4_2(s, &m->p5);
    align4_2(s, &m->p6);
    align4_2(s, &m->p7);
    align4_2(s, &m->p8);
    align4_2(s, &m->p9);
    align4_2(s, &m->p10);
    io_u16(s, &m->a);
    io_u16(s, &m->b);
    io_u16(s, &m->c);
    io_u16(s, &m->d);
    io_u32(s, &m->n0);
    io_u32(s, &m->n1);
    io_u32(s, &m->n2);
    io_u32(s, &m->n3);
    io_u32(s, &m->n4);
    io_u32(s, &m->n5);
    io_u32(s, &m->n6);
    io_u16(s, &m->n8);
    io_u16(s, &m->n9);
    io_u16(s, &m->n10);

    load_n2(s, u32(m->n0), 4, &m->p0, load_c914);
    load_n2(s, u32(m->n1), 8, &m->p1, flp_load_list2);
    load_n2(s, u32(m->n2), 0x24, &m->p2, flp_load_font2);
    load_n2(s, u32(m->n3), 0x1c, &m->p3, flp_load_text2);
    load_n2(s, u32(m->n4), 0x20, &m->p4, load_cb1c);
    load_n2(s, u32(m->n5), 0xc, &m->p5, flp_load_e4f8_2);
    load_n2(s, u32(m->n6), 0x18, &m->p6, flp_load_clip2);
    align4_2(s, nullptr);
    if (u32(s->load)) slot_bytes2(s, 0x18, &m->p7);
    flp_load_clip2(s, 1, m->p7.get());
    flp_load_clip2(s, 0, m->p7.get());
    load_n2(s, u16(m->n8), 0x14, &m->p8, load_c010);
    load_n2(s, u16(m->n9), 8, &m->p9, load_c3b8);
    load_n2(s, u16(m->n10), 1, &m->p10, load_d3cc);
}

// an action's first byte block (the action element's +0 -> its first 8-byte entry's +0)
u8* action_code(u8* action) { return rp(rp(action)); }

// @gow2 00270a94  an ActionScript jump (0x99, s16 offset from the end of the 3-byte op) at b to c
void flp_patch_jump2(u8* action, s32 b, s32 c) {
    const s32 off = c - b - 3;
    action_code(action)[b] = 0x99;
    action_code(action)[b + 1] = u8(off);
    action_code(action)[b + 2] = u8(u32(off) >> 8);
}

// @gow2 00270a38  two little-endian u16 written into an action's code
void flp_patch_u16x2(u8* action, s32 o1, u32 v1, s32 o2, u32 v2) {
    action_code(action)[o1] = u8(v1);
    action_code(action)[o1 + 1] = u8(v1 >> 8);
    action_code(action)[o2] = u8(v2);
    action_code(action)[o2 + 1] = u8(v2 >> 8);
}

u8* vert_y(FlpMovie2* flp, u32 index) { return flp->p8.get() + index * 0x14 + 0x12; }

// ---------------------------------------------------------------- PC: the Options list's PC rows
// (PC code, no PS3 counterpart; see src/gow2/game/pc_options2.cpp.) FLP_ShellA keeps the PS2's ten Options rows
// instead of the PS3's seven: the PS3 patch below is not applied, and the rows the PS3 hid (Progressive Scan, Sound
// Mode, Vibration) and Full Frame (WideScreen, always full on PC) read and write the PS2_PC_* variables
// (Anti-Aliasing, Resolution, Unlocked FPS, VSync). Progressive Scan's turn-on no longer goes to the PS2's
// "is the picture right?" screen: it shows On and sets the variable, as turning it off does.

// the movie's action code (the root clip's action k, first block)
u8* root_action_code(FlpMovie2* flp, u32 k) { return action_code(rp(flp->p7.get() + 4) + k * 0xc); }

// the length of the action op at p (the interpreter's operand sizes, flash_actions2.cpp)
u32 op_len(const u8* p) {
    switch (p[0]) {
    case 0x81: case 0x8b: case 0x8c: case 0x99: case 0x9d: return 3;
    case 0x83: return 5;
    case 0x9f: return 2;
    case 0x96: return p[1] == 0 ? 4 : 6;
    default: return 1;
    }
}

// every pushed / target text `from` in the action's code changed to the pool text at `to`
void repoint_texts(u8* code, const u8* pool, const char* from, u16 to) {
    for (u8* p = code; *p; p += op_len(p)) {
        u8* operand = p[0] == 0x96 && p[1] == 0 ? p + 2 : (p[0] == 0x8b || p[0] == 0x8c) ? p + 1 : nullptr;
        if (!operand) continue;
        const u16 off = u16(operand[0] | operand[1] << 8);
        if (off == 0xffff || std::strcmp(reinterpret_cast<const char*>(pool + off), from) != 0) continue;
        operand[0] = u8(to);
        operand[1] = u8(to >> 8);
    }
}

// the movie's string pool with the PC names added (the old texts keep their offsets); at[k]: kPcTexts[k]'s offset
const char* const kPcTexts[] = {"PS2_PC_AntiAliasing", "/:PS2_PC_AntiAliasing", "PS2_PC_Resolution", "PS2_PC_UnlockedFps",
                                "/:PS2_PC_UnlockedFps", "1", "PS2_PC_VSync", "/:PS2_PC_VSync"};
constexpr u32 kPcTextCount = sizeof kPcTexts / sizeof kPcTexts[0];
bool add_pc_texts(FlpMovie2* flp, u16* at) {
    const u32 old_n = u16(flp->n10);
    u32 add = 0;
    for (const char* t : kPcTexts) add += u32(std::strlen(t)) + 1;
    if (old_n + add > 0xffff) return false;
    u8* pool = static_cast<u8*>(mem::heap_alloc(mem::heap_current(), old_n + add, 0x10));
    std::memcpy(pool, flp->p10.get(), old_n);
    u32 n = old_n;
    for (u32 i = 0; i < kPcTextCount; ++i) {
        at[i] = u16(n);
        std::strcpy(reinterpret_cast<char*>(pool + n), kPcTexts[i]);
        n += u32(std::strlen(kPcTexts[i])) + 1;
    }
    flp->p10 = pool;
    flp->n10 = u16(n);
    return true;
}

// the four rows' variables in an action's code changed to the PC ones
void repoint_pc_rows(u8* code, const u8* pool, const u16* at) {
    repoint_texts(code, pool, "PS2_WideScreen", at[6]);
    repoint_texts(code, pool, "/:PS2_WideScreen", at[7]);
    repoint_texts(code, pool, "PS2_ProgressiveScan", at[0]);
    repoint_texts(code, pool, "/:PS2_ProgressiveScan", at[1]);
    repoint_texts(code, pool, "/:ProgressiveScan", at[1]);
    repoint_texts(code, pool, "PS2_SoundMode", at[2]);
    repoint_texts(code, pool, "PS2_Vibration", at[3]);
    repoint_texts(code, pool, "/:PS2_Vibration", at[4]);
}

// FLP_ShellA (the main menu's Options)
bool flp_patch_pc_shell2(FlpMovie2* flp) {
    // the Options actions: 33 / 39 show the list, 46 / 47 change a row's value (left / right)
    static const u32 kInit[2] = {33, 39}, kChange[2] = {46, 47};
    for (u32 k : kChange) {   // the layout checked: Progressive Scan's turn-on at +0xb3 .. +0xc4, then a jump
        const u8* c = root_action_code(flp, k);
        if (c[0xb3] != 0x96 || c[0xb7] != 0x9f || c[0xb9] != 0x8c || c[0xbc] != 0x96 || c[0xc4] != 0x1d || c[0xc5] != 0x99)
            return false;
    }
    u16 at[kPcTextCount];
    if (!add_pc_texts(flp, at)) return false;
    for (u32 k : {kInit[0], kInit[1], kChange[0], kChange[1]}) repoint_pc_rows(root_action_code(flp, k), flp->p10.get(), at);
    for (u32 k : kChange) {   // turn-on: after showing On, PS2_PC_AntiAliasing = "1" (and a 3-byte jump to the next op)
        u8* c = root_action_code(flp, k);
        const u8 on[12] = {0x96, 0, u8(at[0]), u8(at[0] >> 8), 0x96, 0, u8(at[5]), u8(at[5] >> 8), 0x1d, 0x99, 0, 0};
        std::memcpy(c + 0xb9, on, sizeof on);
    }
    return true;
}

// FLP_HUDA (the pause menu's Options, clip 268): root actions 11 / 12 change Sound Mode, 15 Full Frame, 18 Vibration,
// 19 Progressive Scan; clip 268's action 7 shows the list
bool flp_patch_pc_hud2(FlpMovie2* flp) {
    u8* prog = root_action_code(flp, 19);   // turn-on's "go to the failsafe screen" at +0x35 .. +0x3d
    if (prog[0x35] != 0x8b || prog[0x38] != 0x8c || prog[0x3b] != 0x8b || prog[0x3e] != 0) return false;
    u16 at[kPcTextCount];
    if (!add_pc_texts(flp, at)) return false;
    u8* pool = flp->p10.get();
    for (u32 k : {11u, 12u, 15u, 18u, 19u}) repoint_pc_rows(root_action_code(flp, k), pool, at);
    repoint_pc_rows(action_code(rp(flp->p6.get() + 0x1920 + 4) + 7 * 0xc), pool, at);
    const u8 on[9] = {0x96, 0, u8(at[0]), u8(at[0] >> 8), 0x96, 0, u8(at[5]), u8(at[5] >> 8), 0x1d};   // = "1"
    std::memcpy(prog + 0x35, on, sizeof on);
    return true;
}

// ---------------------------------------------------------------- PC: the Options lists' "Controls" row
// (PC code, no PS3 counterpart; PC controls; GOW1's is add_controls_row in src/gow1/engine/flash_movie.cpp.)
// Both Options lists, FLP_ShellA's (the main menu; rows in the root clip) and FLP_HUDA's (the pause menu; rows in the
// "PauseMenu" clip, 268), get an eleventh row "Controls" under "Controller Display". It opens the PC controls screen:
//  - the row is a copy of Controller Display's clip (its font, colours and On / Off animation) whose edit text shows
//    "/:PS2_49001" (src/gow2/game/pc_options2.cpp answers "Controls"), placed on the same frames as Controller Display
//    under the name "PCControls"; the eleven rows are spread evenly over about the space the ten had (each moved
//    placement gets a new matrix, as the old ones can be shared);
//  - its actions are the movie's own kind of code, spliced in front of the state chains of the list's handlers, with
//    state 11 (unused by the game): up goes Flight Controls (8) -> Controls (11) -> Controller Display (7), down the
//    other way, the button hints changing as on Controller Display. Cross on it plays the select sound and sets
//    "PS2_PC_Controls"; src/engine/engine/pc_options.cpp opens the controls screen over the menu, which stays as it was.
// The movie is checked first; if it is not laid out as expected nothing is changed (the list keeps its ten rows).

struct PcControlsList2 {
    const char* clip;        // the rows' clip by its instance name in the root (null: the root itself)
    const char* var;         // the list's state variable as its handlers push it
    const char* up_label;    // the root frames whose actions move the selection up / down
    const char* down_label;
    u16 cross_flags;         // the cross button condition's flags (5: on press, 9: on release)
    bool frame2;             // the rows switched by "push 'Row:Label'; gotoFrame2" (FLP_ShellA), else by setTarget
    const char* path;        // the rows' and button hints' target path
    s16 first_y, step;       // the eleven rows' places (twips, in the clip)
};

const PcControlsList2 kShellControls2 = {nullptr, "/:ShellOptions_State", "OptionsUp", "OptionsDown", 5, true, "",
                                         1700, 620};
const PcControlsList2 kHudControls2 = {"PauseMenu", "PauseOptions_State", "PressUp", "PressDown", 9, false,
                                       "/PauseMenu/", -2900, 610};

// the eleven rows from the top; the new one is "PCControls"
const char* const kPcRows2[11] = {"WideScreen", "ProgressiveScan", "MessageTips", "MusicVolume", "SFXVolume", "SoundMode",
                                  "Controller", "PCControls", "FlightControls", "Vibration", "Return"};

// the GOW2 graph's shapes: a clip (0x18) +0 its tracks (8: +0 the placements, +4 the depth, +6 their count), +4 its
// frame actions (0xc: +0 the code blocks (8: +0 the code, +4 its length), +6 their count, +8 the label), +0xa the
// tracks' count, +0xc the actions'; a placement (10) +0 frame, +2 character, +4 matrix, +6 colour transform, +8 name
u8* clip_track(u8* clip, u32 d) { return rp(clip) + d * 8; }
u32 clip_tracks(const u8* clip) { return ru16(clip + 0xa); }
u8* track_place(u8* t, u32 i) { return rp(t) + i * 10; }
u32 track_count(const u8* t) { return ru16(t + 6); }

u8* pc_alloc2(u32 size) {
    auto* p = static_cast<u8*>(mem::heap_alloc(mem::heap_current(), size, 0x10));
    std::memset(p, 0, size);
    return p;
}

// the array at `slot` (n elements of `stride` bytes) copied with room for `add` more; the slot points at the copy (the
// old array stays as it was). Returns the first new element.
u8* pc_grow2(void* slot, u32 n, u32 stride, u32 add) {
    u8* q = pc_alloc2((n + add) * stride);
    std::memcpy(q, rp(slot), n * stride);
    wp(slot, q);
    return q + n * stride;
}

// the string pool with room for new texts (an existing equal text is used again)
struct PoolAdd2 {
    FlpMovie2* flp;
    u8* pool;
    u32 n, cap;
    bool full = false;
    PoolAdd2(FlpMovie2* f, u32 extra) : flp(f), n(u16(f->n10)), cap(n + extra) {
        pool = pc_alloc2(cap);
        std::memcpy(pool, f->p10.get(), n);
        f->p10 = pool;
    }
    ~PoolAdd2() { flp->n10 = u16(n); }
    u16 get(const char* s) {
        const u32 len = u32(std::strlen(s)) + 1;
        for (u32 o = 0; o + len <= n; o += u32(std::strlen(reinterpret_cast<char*>(pool + o))) + 1)
            if (std::memcmp(pool + o, s, len) == 0) return u16(o);
        if (n + len > cap) {
            full = true;
            return 0;
        }
        std::memcpy(pool + n, s, len);
        n += len;
        return u16(n - len);
    }
};

const char* pool_text(FlpMovie2* flp, u16 off) {
    return off == 0xffff ? nullptr : reinterpret_cast<const char*>(flp->p10.get() + off);
}

bool place_named2(FlpMovie2* flp, const u8* pl, const char* name) {
    const char* s = pool_text(flp, ru16(pl + 8));
    return s && std::strcmp(s, name) == 0;
}

// the first track of the clip with a placement named `name` (null: none), and that placement
u8* track_named2(FlpMovie2* flp, u8* clip, const char* name, u8** place = nullptr) {
    for (u32 d = 0; d < clip_tracks(clip); ++d) {
        u8* t = clip_track(clip, d);
        for (u32 i = 0; i < track_count(t); ++i)
            if (place_named2(flp, track_place(t, i), name)) {
                if (place) *place = track_place(t, i);
                return t;
            }
    }
    return nullptr;
}

u16 chr_kind2(FlpMovie2* flp, u16 chr) { return ru16(flp->p0.get() + u32(chr) * 4); }
u16 chr_index2(FlpMovie2* flp, u16 chr) { return ru16(flp->p0.get() + u32(chr) * 4 + 2); }

// the root frame labelled `label`: its first code block (+0 the code, +4 its length), null: none
u8* labelled_block2(FlpMovie2* flp, const char* label) {
    u8* root = flp->p7.get();
    for (u32 k = 0; k < ru16(root + 0xc); ++k) {
        u8* a = rp(root + 4) + k * 0xc;
        const char* s = pool_text(flp, ru16(a + 8));
        if (s && std::strcmp(s, label) == 0 && ru16(a + 6)) return rp(a);
    }
    return nullptr;
}

// the offset of the code's first push of exactly `text` (0: none; no handler starts with it)
u32 first_push2(FlpMovie2* flp, const u8* code, const char* text) {
    for (u32 o = 0; code[o]; o += op_len(code + o)) {
        if (code[o] != 0x96 || code[o + 1] != 0) continue;
        const char* s = pool_text(flp, u16(code[o + 2] | code[o + 3] << 8));
        if (s && std::strcmp(s, text) == 0) return o;
    }
    return 0;
}

// the one button condition watching cross with `flags` whose code pushes `var` (+0 the code, +4 its length), null:
// none or more than one
u8* cross_block2(FlpMovie2* flp, u16 flags, const char* var) {
    u8* found = nullptr;
    for (u32 i = 0; i < u32(flp->n5); ++i) {
        u8* b = flp->p5.get() + i * 0xc;
        for (u32 j = 0; j < ru16(b + 8); ++j) {
            u8* c = rp(b + 4) + j * 0x10;
            if (ru32(c + 8) != 0x40 || ru16(c + 0xc) != flags || !rp(c) || !first_push2(flp, rp(c), var)) continue;
            if (found) return nullptr;
            found = c;
        }
    }
    return found;
}

// the code's insertion point for the new state blocks: its first push of the state variable (0: none), checked to
// end with the end op where its length says
u32 chain_start2(FlpMovie2* flp, u8* block, const char* var) {
    if (!block || ru32(block + 4) < 2) return 0;
    const u8* code = rp(block);
    u32 o = 0;
    while (code[o]) o += op_len(code + o);
    if (o != ru32(block + 4) - 1) return 0;
    return first_push2(flp, code, var);
}

// GOW2 action code: pushes and targets by pool offset, 3-byte jumps from the end of the op
struct Asm2 {
    PoolAdd2* P;
    u8 b[0x300];
    u32 n = 0;
    void op(u8 o) { b[n++] = o; }
    void op16(u8 o, u16 v) {
        b[n++] = o;
        b[n++] = u8(v);
        b[n++] = u8(v >> 8);
    }
    void push(const char* s) {
        const u16 v = P->get(s);
        b[n++] = 0x96;
        b[n++] = 0;
        b[n++] = u8(v);
        b[n++] = u8(v >> 8);
    }
    void set(const char* var, const char* value) {   // var = value
        push(var);
        push(value);
        op(0x1d);
    }
    // a row or hint to its On / Off: "push 'Row:Label'; gotoFrame2 play" or "setTarget path; gotoLabel; play;
    // setTarget ''", as the list's handlers do it
    void show(const PcControlsList2& L, const char* name, const char* label, bool hint) {
        if (L.frame2 && !hint) {
            push((std::string(name) + ":" + label).c_str());
            b[n++] = 0x9f;
            b[n++] = 1;
            return;
        }
        op16(0x8b, P->get((std::string(L.path) + name).c_str()));
        op16(0x8c, P->get(label));
        op(0x06);
        op16(0x8b, P->get(""));
    }
    u32 branch(u8 o) {   // an if (0x9d) or jump (0x99), aimed by land()
        const u32 at = n;
        op16(o, 0);
        return at;
    }
    void land(u32 at, u32 to) {
        const s32 off = s32(to) - s32(at + 3);
        b[at + 1] = u8(off);
        b[at + 2] = u8(u32(off) >> 8);
    }
    u32 if_is(const char* var, const char* value) {   // "if (var == value) {", the branch past it aimed by land()
        push(var);
        op(0x1c);
        push(value);
        op(0x0e);
        op(0x12);
        return branch(0x9d);
    }
};

// the assembled blocks put in front of the code at `at` (a new copy; the block points at it), their jumps `ends` aimed
// at the code's end op; the old code's jumps keep their targets (one aimed at `at` now runs the new blocks first)
void splice_blocks2(u8* block, u32 at, Asm2& a, const u32* ends, u32 n_ends) {
    const u8* code = rp(block);
    const u32 len = ru32(block + 4);
    for (u32 i = 0; i < n_ends; ++i) a.land(ends[i], len - 1 + a.n - at);
    u8* out = pc_alloc2(len + a.n);
    std::memcpy(out, code, at);
    std::memcpy(out + at, a.b, a.n);
    std::memcpy(out + at + a.n, code + at, len - at);
    for (u32 o = 0; code[o]; o += op_len(code + o)) {
        if (code[o] != 0x99 && code[o] != 0x9d) continue;
        const u32 t = u32(s32(o + 3) + s32(s16(u16(code[o + 1] | code[o + 2] << 8))));
        const u32 from = o < at ? o : o + a.n;
        const u32 to = t <= at ? t : t + a.n;
        const s32 off = s32(to) - s32(from + 3);
        out[from + 1] = u8(off);
        out[from + 2] = u8(u32(off) >> 8);
    }
    wp(block, out);
    *reinterpret_cast<be<u32>*>(block + 4) = len + a.n;
}

bool add_controls_row2(FlpMovie2* flp, const PcControlsList2& L) {
    // ---- checks
    u8* root = flp->p7.get();
    s32 clip = -1;   // the rows' clip in p6 (-1: the root)
    if (L.clip) {
        u8* pl = nullptr;
        if (!track_named2(flp, root, L.clip, &pl)) return false;
        const u16 c = ru16(pl + 2);
        if (chr_kind2(flp, c) != 7 || chr_index2(flp, c) >= u32(flp->n6)) return false;
        clip = chr_index2(flp, c);
    }
    auto list = [&] { return clip < 0 ? root : flp->p6.get() + u32(clip) * 0x18; };
    for (const char* r : kPcRows2)
        if ((std::strcmp(r, "PCControls") == 0) == (track_named2(flp, list(), r) != nullptr)) return false;
    // the template: Controller Display's clip, one track showing one edit text
    u8* tpl = nullptr;
    u8* ct = track_named2(flp, list(), "Controller", &tpl);
    const u16 tchr = ru16(tpl + 2);
    if (chr_kind2(flp, tchr) != 7 || chr_index2(flp, tchr) >= u32(flp->n6)) return false;
    u8* tdef = flp->p6.get() + chr_index2(flp, tchr) * 0x18;
    if (clip_tracks(tdef) != 1 || !track_count(clip_track(tdef, 0))) return false;
    u8* ttext = clip_track(tdef, 0);
    const u16 text_chr = ru16(track_place(ttext, 0) + 2);
    if (chr_kind2(flp, text_chr) != 5 || chr_index2(flp, text_chr) >= u32(flp->n4)) return false;
    for (u32 i = 0; i < track_count(ttext); ++i)
        if (ru16(track_place(ttext, i) + 2) != text_chr) return false;
    // the handlers
    u8* up = labelled_block2(flp, L.up_label);
    u8* down = labelled_block2(flp, L.down_label);
    u8* cross = cross_block2(flp, L.cross_flags, L.var);
    const u32 at_up = chain_start2(flp, up, L.var), at_down = chain_start2(flp, down, L.var);
    const u32 at_cross = chain_start2(flp, cross, L.var);
    if (!at_up || !at_down || !at_cross) return false;
    // the matrices to add: every placement of the rows, the new one's (a copy of Controller Display's) counted twice
    u32 moved = 0;
    for (const char* r : kPcRows2) {
        const char* name = std::strcmp(r, "PCControls") == 0 ? "Controller" : r;
        for (u32 d = 0; d < clip_tracks(list()); ++d)
            for (u32 i = 0; i < track_count(clip_track(list(), d)); ++i)
                moved += place_named2(flp, track_place(clip_track(list(), d), i), name);
    }
    if (u32(u16(flp->n8)) + moved > 0xffff || u32(u16(flp->n10)) + 0x400 > 0xffff) return false;

    PoolAdd2 P(flp, 0x400);
    // ---- the row
    // its label: a copy of Controller Display's edit text showing the PC message
    const u32 edit_idx = flp->n4;
    u8* ne = pc_grow2(&flp->p4, edit_idx, 0x20, 1);
    std::memcpy(ne, flp->p4.get() + chr_index2(flp, text_chr) * 0x20, 0x20);
    wu16(ne, P.get("/:PS2_49001"));
    flp->n4 = edit_idx + 1;
    // its characters: the edit text and the clip
    const u32 clip_idx = flp->n6;
    const u16 new_text_chr = u16(u32(flp->n0)), new_clip_chr = u16(u32(flp->n0) + 1);
    u8* ch = pc_grow2(&flp->p0, flp->n0, 4, 2);
    wu16(ch, 5);
    wu16(ch + 2, u16(edit_idx));
    wu16(ch + 4, 7);
    wu16(ch + 6, u16(clip_idx));
    flp->n0 = u32(flp->n0) + 2;
    // its clip: Controller Display's, its one track showing the new edit text (tdef stays readable: the old p6 is kept)
    u8* nd = pc_grow2(&flp->p6, clip_idx, 0x18, 1);
    flp->n6 = clip_idx + 1;
    std::memcpy(nd, tdef, 0x18);
    u8* ntrack = pc_alloc2(8);
    std::memcpy(ntrack, ttext, 8);
    u8* nplaces = pc_alloc2(track_count(ttext) * 10);
    std::memcpy(nplaces, rp(ttext), track_count(ttext) * 10);
    for (u32 i = 0; i < track_count(ttext); ++i) wu16(nplaces + i * 10 + 2, new_text_chr);
    wp(ntrack, nplaces);
    wp(nd, ntrack);
    // its placements in the list: Controller Display's (the run named "Controller" and the removal after it)
    const u16 name_off = P.get("PCControls");
    u8* def = list();   // (p6 was copied: the list's clip is the new copy's)
    ct = track_named2(flp, def, "Controller");
    u8* rplaces = pc_alloc2((track_count(ct) + 1) * 10);
    u32 rn = 0;
    bool in_run = false;
    for (u32 i = 0; i < track_count(ct); ++i) {
        const u8* p = track_place(ct, i);
        u8* q = rplaces + rn * 10;
        if (place_named2(flp, p, "Controller")) {
            std::memcpy(q, p, 10);
            wu16(q + 2, new_clip_chr);
            wu16(q + 8, name_off);
            ++rn;
            in_run = true;
        } else if (in_run) {
            wu16(q, ru16(p));   // removed: character 0
            wu16(q + 8, 0xffff);
            ++rn;
            in_run = false;
        }
    }
    const u32 depths = clip_tracks(def);
    u8* tracks = pc_alloc2((depths + 1) * 8);
    std::memcpy(tracks, rp(def), depths * 8);
    u8* nt = tracks + depths * 8;
    wp(nt, rplaces);
    wu16(nt + 4, ru16(ct + 4));   // drawn at Controller Display's depth (the rows do not overlap)
    wu16(nt + 6, u16(rn));
    wp(def, tracks);
    wu16(def + 0xa, u16(depths + 1));

    // ---- the eleven rows spread evenly: each placement a new matrix, moved by its row's step
    u8* mx = pc_grow2(&flp->p8, u16(flp->n8), 0x14, moved);
    u16 next = u16(flp->n8);
    flp->n8 = u16(u32(u16(flp->n8)) + moved);
    for (u32 r = 0; r < 11; ++r) {
        s32 base = 0;
        bool have_base = false;
        for (u32 d = 0; d < clip_tracks(def); ++d) {
            u8* t = clip_track(def, d);
            for (u32 i = 0; i < track_count(t); ++i) {
                u8* pl = track_place(t, i);
                if (!place_named2(flp, pl, kPcRows2[r])) continue;
                const u32 m = ru16(pl + 4);
                const s32 y = m ? s32(s16(ru16(flp->p8.get() + m * 0x14 + 0x12))) : 0;
                if (!have_base) base = y, have_base = true;
                if (m) {
                    std::memcpy(mx, flp->p8.get() + m * 0x14, 0x14);
                } else {   // (the parent's: identity)
                    std::memset(mx, 0, 0x14);
                    *reinterpret_cast<be<u32>*>(mx) = 0x10000u;
                    *reinterpret_cast<be<u32>*>(mx + 0xc) = 0x10000u;
                }
                wu16(mx + 0x12, u16(s16(y + s32(L.first_y) + s32(r) * s32(L.step) - base)));
                wu16(pl + 4, next++);
                mx += 0x14;
            }
        }
    }

    // ---- its actions
    u32 ends[2];
    {   // up: Flight Controls -> Controls -> Controller Display
        Asm2 a{&P};
        u32 s = a.if_is(L.var, "8");
        a.show(L, "FlightControls", "Off", false);
        a.show(L, "PCControls", "On", false);
        a.show(L, "ButtonSelectBack", "On", true);
        a.show(L, "ButtonBack", "Off", true);
        a.set(L.var, "11");
        ends[0] = a.branch(0x99);
        a.land(s, a.n);
        s = a.if_is(L.var, "11");
        a.show(L, "PCControls", "Off", false);
        a.show(L, "Controller", "On", false);
        a.set(L.var, "7");
        ends[1] = a.branch(0x99);
        a.land(s, a.n);
        if (P.full) return false;
        splice_blocks2(up, at_up, a, ends, 2);
    }
    {   // down: Controller Display -> Controls -> Flight Controls
        Asm2 a{&P};
        u32 s = a.if_is(L.var, "7");
        a.show(L, "Controller", "Off", false);
        a.show(L, "PCControls", "On", false);
        a.set(L.var, "11");
        ends[0] = a.branch(0x99);
        a.land(s, a.n);
        s = a.if_is(L.var, "11");
        a.show(L, "PCControls", "Off", false);
        a.show(L, "FlightControls", "On", false);
        a.show(L, "ButtonSelectBack", "Off", true);
        a.show(L, "ButtonBack", "On", true);
        a.set(L.var, "8");
        ends[1] = a.branch(0x99);
        a.land(s, a.n);
        if (P.full) return false;
        splice_blocks2(down, at_down, a, ends, 2);
    }
    {   // cross on Controls: the select sound, the controls screen
        Asm2 a{&P};
        const u32 s = a.if_is(L.var, "11");
        a.set("PS2_Sound1", "SND_MM_SELECT");
        a.set("PS2_PC_Controls", "1");
        ends[0] = a.branch(0x99);
        a.land(s, a.n);
        if (P.full) return false;
        splice_blocks2(cross, at_cross, a, ends, 1);
    }
    return true;
}

// @gow2 00275dc0  the FLP_ShellA / FLP_HUDA patches: a list's rows spread evenly between the first and last
// (6 steps; 0xea84 = off screen), and jumps / constants in their actions
void flp_patch2(ObjClass*, RecordHeader* rec, FlpMovie2* flp) {
    if (std::strcmp("FLP_ShellA", rec->name) == 0) g_pc_flp_shell2 = addr_of(flp);
    if (std::strcmp("FLP_ShellA", rec->name) == 0 && flp_patch_pc_shell2(flp)) {   // PC: all ten rows (above)
        add_controls_row2(flp, kShellControls2);   // PC: and the Controls row
        return;
    }
    if (std::strcmp("FLP_ShellA", rec->name) == 0) {
        u8* v = flp->p8.get();
        const u16 a16 = u16(ru16(v + 0x4b9e) + 0x2ee);
        const s32 last = s16(u16(ru16(v + 0x4b3a) - 0x2ee));
        wu16(v + 0x4b9e, a16);
        const s32 q = (last - s32(s16(a16))) / 6;
        wu16(v + 0x4bc6, 0xea84);
        wu16(v + 0x4bee, u16(a16 + q));
        wu16(v + 0x4c16, u16(a16 + q));
        wu16(v + 0x4b76, u16(a16 + 2 * q));
        wu16(v + 0x4b62, u16(a16 + 3 * q));
        wu16(v + 0x4bda, 0xea84);
        wu16(v + 0x4b4e, u16(a16 + 4 * q));
        wu16(v + 0x4b8a, u16(a16 + 5 * q));
        wu16(v + 0x4bb2, 0xea84);
        wu16(v + 0x4b3a, u16(a16 + 6 * q));
        u8* act = rp(flp->p7.get() + 4) + 0x210;
        flp_patch_jump2(act, 0xa7, 0x81);
        flp_patch_u16x2(act, 0x141, 0x215c, 0x15f, 0xd45);
        flp_patch_u16x2(act, 0x1db, 0x21b4, 0x1f9, 0xdaa);
        act = rp(flp->p7.get() + 4) + 0x21c;
        flp_patch_jump2(act, 0x47, 0x6d);
        action_code(act)[0x175] = 0x93;
        action_code(act)[0x176] = 0x21;
        flp_patch_jump2(act, 0x179, 0x19f);
        flp_patch_jump2(act, 0xdf, 0x105);
        return;
    }
    if (std::strcmp("FLP_HUDA", rec->name) != 0) return;
    g_pc_flp_hud2 = addr_of(flp);
    state_word(0x18) = u32(state_word(0x18)) + 1;
    if (flp_patch_pc_hud2(flp)) {   // PC: all the pause menu's Options rows (above)
        add_controls_row2(flp, kHudControls2);   // PC: and the Controls row
        return;
    }
    u8* clip = flp->p6.get() + 0x1920;   // clip 268
    // frame list k's first frame's u16 at +off: a vertex index
    auto idx = [&](u32 list, u32 off) { return u32(ru16(rp(rp(clip) + list) + off)); };
    u8* first = vert_y(flp, idx(0xb8, 4));
    const u16 a16 = u16(ru16(first) + 0x2ee);
    const u16 last16 = ru16(vert_y(flp, idx(0x80, 0x18)));
    wu16(first, a16);
    const s32 q = (s32(s16(u16(last16 - 0x2ee))) - s32(s16(a16))) / 6;
    wu16(vert_y(flp, idx(0xc8, 4)), 0xea84);
    wu16(vert_y(flp, idx(0xd8, 4)), u16(a16 + q));
    wu16(vert_y(flp, idx(0xa0, 4)), u16(a16 + 2 * q));
    wu16(vert_y(flp, idx(0x90, 0x2c)), u16(a16 + 3 * q));
    wu16(vert_y(flp, idx(0xd0, 4)), 0xea84);
    wu16(vert_y(flp, idx(0x88, 0x22)), u16(a16 + 4 * q));
    wu16(vert_y(flp, idx(0xb0, 4)), u16(a16 + 5 * q));
    wu16(vert_y(flp, idx(0xc0, 4)), 0xea84);
    wu16(vert_y(flp, idx(0x80, 0x18)), u16(a16 + 6 * q));
    u8* act = rp(flp->p7.get() + 4) + 0x6c;
    flp_patch_jump2(act, 0x7cb, 0x795);
    flp_patch_u16x2(act, 0x87a, 0x7883, 0x8a7, 0x6f);
    flp_patch_u16x2(act, 0x936, 0x78c3, 0x959, 0x21d);
    act = rp(flp->p7.get() + 4) + 0x78;
    flp_patch_jump2(act, 0x742, 0x781);
    flp_patch_jump2(act, 0x813, 0x83e);
    flp_patch_jump2(act, 0x8c5, 0x8f3);
}

// @gow2 00270ae4  a name list's entries: index -1 -> none, else the index-th type-7 object of the bound list
void flp_bind_list2(ObjClass*, FlpMovie2*, u8* list) {
    u16 n = ru16(list + 6);
    for (u16 i = 0; i < n; ++i) {
        u8* e = rp(list) + u32(i) * 8;
        const u32 want = ru32(e + 4);
        if (want == 0xffffffffu) {
            wp(e + 4, nullptr);
            n = ru16(list + 6);
            continue;
        }
        u8* head = ptr<u8>(u32(state_word(0)));
        u32 k = 0;
        for (u8* node = rp(head); node != head; node = rp(node)) {
            u8* obj = rp(node + 8);
            if (ru16(obj + 2) != 7) continue;
            if (want == k++) {
                wp(e + 4, obj);
                n = ru16(list + 6);
                break;
            }
        }
    }
}

}  // namespace

// @gow2 0027788c  the flash server's slot 0x28: an FLP record
ObjHdr* flp_record_load2(ObjClass* cls, RecordHeader* rec, u8* payload) {
    u8* data = payload;
    if (!(u16(rec->flags) & kRecordOwnBuffer)) {
        data = static_cast<u8*>(mem::heap_alloc(mem::heap_current(), rec->size, 0x10));
        std::memcpy(data, payload, rec->size);   // @lib gow2 0036ade0 memcpy
    } else {
        rec->flags = u16(u16(rec->flags) | 0x5000);
    }
    FlpIo io;
    io.file = nullptr;
    io.cursor = data;
    io.base = data;
    io.load = 1;
    FlpMovie2* flp = nullptr;
    flp_parse2(&io, &flp);
    flp_patch2(cls, rec, flp);
    // "go" + the record's name after "FLP_" (e.g. FLP_ShellA -> goShellA)
    char name[0x20] = {'g', 'o'};
    std::strcpy(name + 2, rec->name + 4);   // @lib gow2 00372ad8 strcpy
    auto* go = static_cast<u8*>(find_named(name));
    state_word(0) = ru32(go + 4);
    for (u32 i = 0; i < u32(flp->n1); ++i) flp_bind_list2(cls, flp, flp->p1.get() + i * 8);
    for (u32 i = 0; i < u32(flp->n2); ++i) {
        u8* font = flp->p2.get() + i * 0x24;
        for (u32 j = 0; j < ru32(font + 0x10); ++j) {
            if (rp(font + 4)) flp_bind_list2(cls, flp, rp(font + 4) + j * 8);
        }
    }
    return reinterpret_cast<ObjHdr*>(flp);
}

}  // namespace gowc::engine

namespace gowc::engine {
// PC feature: GOW1's static-text hook for the Controller Display's right-stick labels (flash_movie.cpp; the shared
// flash_text.cpp calls it). GOW2's diagram shows messages instead: src/gow2/game/pc_options2.cpp answers those.
struct FlpMovie;
void pc_stick_label_drawn(const u8*, FlpMovie*) {}
void pc_res_label_drawn(const u8*, FlpMovie*) {}   // (issue #85: GOW2's Resolution values are messages too)
}  // namespace gowc::engine
