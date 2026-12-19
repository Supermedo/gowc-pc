// SuperMedo God of War Collection PC - decompiled GOW1: class 21 Flash movies (FLP_HUD / FLP_Shell).
// Little-endian Scaleform-like graph. Load = xfer then bswap; save = bswap, xfer, bswap. file==null is
// in-place: xfer only advances the cursor (the dest already is the payload).
#include <cstring>
#include <initializer_list>
#include <string>
#include <unordered_map>
#include <utility>

#include "gowc/arena.h"
#include "platform/pc_camera.h"
#include "platform/settings.h"
#include "gow1/engine/flash_movie.h"
#include "gow1/engine/flash_player.h"

#include "engine/engine/flp_io.h"

#include "gow1/engine/frame_registry.h"
#include "gow1/engine/level_file.h"
#include "gow1/mem/heap.h"

extern "C" {
extern gowc::u8 g_0069e7e8[0x40];
extern gowc::be<gowc::u16> g_0052b298[0x100];   // glyph widths
gowc::u32 fn_0031bb88(const void* p, gowc::u32 size, gowc::u32 n, void* f);
int fn_0031bab8(void* f, gowc::s32 offset, int whence);
gowc::s32 fn_0031bb2c(void* f);
}

namespace gowc::engine {

const char* pc_res_label(s32 frame);   // engine/pc_options.cpp (issue #85: the Resolution row's labels)
u32 pc_res_label_gen();

namespace {

using namespace flp;
// FlpIo, ru16/ru32/wu16/rp/wp, xfer, io_u32 / io_u16 / io_u8 and the leaf readers load_c914 / c3b8 / c010 / c6a0 /
// c5b8 / ca34 / be3c / d3cc / d2bc / cb1c moved to src/engine/engine/flp_io.h/.cpp (GOW2 shares them).

// @gow1 0017d484
void align4(FlpIo* s, void* dest) {
    const u32 pos = s->file.get() ? u32(fn_0031bb2c(s->file.get())) : u32(s->cursor.get() - s->base.get());
    const u32 skip = ((-pos) & 3u) + (dest ? 4u : 0u);
    if (void* f = s->file.get()) {
        if (!u32(s->load)) fn_0031bb88(g_0069e7e8, skip, 1, f);
        else fn_0031bab8(f, s32(skip), 1);
    } else {
        s->cursor = s->cursor.get() + skip;
    }
    if (u32(s->load) && dest) wp(dest, nullptr);
}

u8* slot_bytes(FlpIo* s, u32 n, void* slot) {
    if (!u32(s->load)) return rp(slot);
    u8* p = nullptr;
    if (n) p = s->file.get() ? static_cast<u8*>(mem::alloc(n)) : s->cursor.get();
    wp(slot, p);
    return p;
}

template <class F>
void load_n(FlpIo* s, u32 n, u32 stride, void* slot, F fn) {
    align4(s, nullptr);
    u8* p = slot_bytes(s, n * stride, slot);
    for (s32 i = 0; i < s32(n); ++i) fn(s, 1, p + u32(i) * stride);
    for (s32 i = 0; i < s32(n); ++i) fn(s, 0, p + u32(i) * stride);
}

void load_d8d8(FlpIo* s, int phase, u8* o);
void load_da90(FlpIo* s, int phase, u8* o);
void load_d5e4(FlpIo* s, int phase, u8* o);
void load_dd34(FlpIo* s, int phase, u8* o);
void load_dfa4(FlpIo* s, int phase, u8* o);
void load_e4f8(FlpIo* s, int phase, u8* o);
void load_eddc(FlpIo* s, int phase, u8* o);
void load_e750(FlpIo* s, int phase, u8* o);
void load_f034(FlpIo* s, int phase, u8* o);

// @gow1 0017d8d8
void load_d8d8(FlpIo* s, int phase, u8* o) {
    if (phase) {
        io_u32(s, o);
        align4(s, o + 4);
        return;
    }
    load_n(s, ru32(o), 1, o + 4, load_d2bc);
}

// @gow1 0017da90
void load_da90(FlpIo* s, int phase, u8* o) {
    if (phase) {
        io_u16(s, o);
        io_u16(s, o + 2);
        align4(s, o + 4);
        io_u16(s, o + 8);
        return;
    }
    load_n(s, ru16(o + 2), 8, o + 4, load_d8d8);
}

// @gow1 0017d5e4
void load_d5e4(FlpIo* s, int phase, u8* o) {
    if (phase) {
        io_u32(s, o);
        align4(s, o + 4);
        io_u32(s, o + 8);
        io_u16(s, o + 0xc);
        return;
    }
    load_n(s, ru32(o), 1, o + 4, load_d2bc);
}

// @gow1 0017dd34
void load_dd34(FlpIo* s, int phase, u8* o) {
    if (phase) {
        io_u16(s, o);
        io_u16(s, o + 2);
        align4(s, o + 4);
        return;
    }
    load_n(s, ru16(o + 2), 10, o + 4, load_c6a0);
}

// @gow1 0017dfa4
void load_dfa4(FlpIo* s, int phase, u8* o) {
    if (phase) {
        io_u16(s, o);
        io_u16(s, o + 2);
        io_u16(s, o + 4);
        io_u16(s, o + 6);
        io_u16(s, o + 8);
        io_u16(s, o + 0xa);
        io_u16(s, o + 0xc);
        align4(s, o + 0x10);
        align4(s, o + 0x14);
        return;
    }
    load_n(s, ru16(o + 2), 8, o + 0x10, load_dd34);
    load_n(s, ru16(o + 4), 0xc, o + 0x14, load_da90);
}

// @gow1 0017e4f8  (GOW2 0x273a2c: flp_load_e4f8_2 in src/gow2/engine/flp_load2.cpp)
void load_e4f8(FlpIo* s, int phase, u8* o) {
    if (phase) {
        align4(s, o);
        align4(s, o + 4);
        io_u16(s, o + 8);
        return;
    }
    align4(s, nullptr);
    if (u32(s->load)) slot_bytes(s, 0x18, o);
    load_dfa4(s, 1, rp(o));
    load_dfa4(s, 0, rp(o));
    load_n(s, ru16(o + 8), 0x10, o + 4, load_d5e4);
}

// @gow1 0017eddc
void load_eddc(FlpIo* s, int phase, u8* o) {
    if (phase) {
        io_u16(s, o);
        io_u16(s, o + 2);
        align4(s, o + 4);
        return;
    }
    load_n(s, ru16(o + 2), 8, o + 4, load_be3c);
}

// @gow1 0017e750
void load_e750(FlpIo* s, int phase, u8* o) {
    if (phase) {
        io_u32(s, o);
        io_u32(s, o + 4);
        io_u32(s, o + 8);
        io_u32(s, o + 0xc);
        io_u16(s, o + 0x10);
        io_u16(s, o + 0x12);
        align4(s, o + 0x18);
        io_u32(s, o + 0x14);
        io_u32(s, o + 0x1c);
        io_u32(s, o + 0x20);
        return;
    }
    load_n(s, ru32(o + 0x14), 1, o + 0x18, load_d2bc);
}

// @gow1 0017f034
void load_f034(FlpIo* s, int phase, u8* o) {
    if (phase) {
        io_u32(s, o);
        io_u16(s, o + 4);
        io_u16(s, o + 6);
        io_u16(s, o + 8);
        io_u16(s, o + 0xa);
        io_u16(s, o + 0xc);
        align4(s, o + 0x10);
        align4(s, o + 0x14);
        align4(s, o + 0x18);
        align4(s, o + 0x1c);
        io_u32(s, o + 0x20);
        return;
    }
    const u32 n = ru32(o);
    const u16 flags = ru16(o + 0xc);
    if (flags & 2) load_n(s, n, 8, o + 0x10, load_eddc);
    if (flags & 4) load_n(s, n, 8, o + 0x14, load_eddc);
    load_n(s, n, 2, o + 0x18, load_c5b8);
    if (flags & 1) load_n(s, 0x100, 2, o + 0x1c, load_ca34);
    else load_n(s, n, 2, o + 0x1c, load_ca34);
}

// @gow1 0017f870
void flp_parse(FlpIo* s, FlpMovie** out) {
    FlpMovie* m;
    if (u32(s->load)) {
        if (!s->file.get()) m = reinterpret_cast<FlpMovie*>(s->cursor.get());
        else {
            m = static_cast<FlpMovie*>(mem::alloc(0x60));
            m->magic = 0x21;
        }
        *out = m;
        u32 keep;
        std::memcpy(&keep, m, 4);
        u32 dummy = 0;
        io_u32(s, &dummy);
        std::memcpy(m, &keep, 4);
    } else {
        m = *out;
        io_u32(s, m);
    }
    io_u16(s, &m->a);
    io_u16(s, &m->b);
    io_u16(s, &m->c);
    io_u16(s, &m->d);
    io_u32(s, &m->n0);
    align4(s, &m->p0);
    io_u32(s, &m->n1);
    align4(s, &m->p1);
    io_u32(s, &m->n2);
    align4(s, &m->p2);
    io_u32(s, &m->n3);
    align4(s, &m->p3);
    io_u32(s, &m->n4);
    align4(s, &m->p4);
    io_u32(s, &m->n5);
    align4(s, &m->p5);
    io_u32(s, &m->n6);
    align4(s, &m->p6);
    align4(s, &m->p7);
    io_u16(s, &m->n8);
    align4(s, &m->p8);
    io_u16(s, &m->n9);
    align4(s, &m->p9);
    io_u16(s, &m->n10);
    align4(s, &m->p10);

    load_n(s, u32(m->n0), 4, &m->p0, load_c914);
    load_n(s, u32(m->n1), 8, &m->p1, load_eddc);
    load_n(s, u32(m->n2), 0x24, &m->p2, load_f034);
    load_n(s, u32(m->n3), 0x24, &m->p3, load_e750);
    load_n(s, u32(m->n4), 0x20, &m->p4, load_cb1c);
    load_n(s, u32(m->n5), 0xc, &m->p5, load_e4f8);
    load_n(s, u32(m->n6), 0x18, &m->p6, load_dfa4);
    align4(s, nullptr);
    if (u32(s->load)) slot_bytes(s, 0x18, &m->p7);
    load_dfa4(s, 1, m->p7.get());
    load_dfa4(s, 0, m->p7.get());
    load_n(s, u16(m->n8), 0x14, &m->p8, load_c010);
    load_n(s, u16(m->n9), 8, &m->p9, load_c3b8);
    load_n(s, u16(m->n10), 1, &m->p10, load_d3cc);
}

// @gow1 0017b6b4
void flp_patch_jump(u8* obj, s32 b, s32 c) {
    u8* mid = rp(obj + 4);
    u8* base = rp(mid + 4);
    const s32 i = c - b - 5;
    base[b] = 0x99;
    base[b + 1] = 2;
    base[b + 2] = 0;
    base[b + 3] = u8(i);
    base[b + 4] = u8(u32(i) >> 8);
}

void fill_1080(u8* table, u16 count) {
    if (count <= 1) return;
    for (u16 i = 0; i < u16(count - 1); ++i) wu16(table + u32(i) * 10 + 4, 0x1080);
}

void patch_hud(FlpMovie* flp) {
    u8* verts = flp->p8.get();
    u8* obj = rp(flp->p6.get() + 0x15e8);
    const s16 a = s16(s32(s16(ru16(verts + 0x14a3a))) + 0x2ee);
    wu16(verts + 0x14a3a, u16(a));
    const s16 b = s16(s32(ru16(verts + 0x10d36)) - 0x2ee);
    const s32 diff = s32(b) - s32(a);
    const s16 q = s16(diff / 4);
    u8* t9c = rp(obj + 0x9c);
    const u16 i0 = ru16(t9c + 4);
    fill_1080(t9c, ru16(obj + 0x9a));
    const s16 a2 = s16(s32(q) + s32(a) + s32(q));
    const s16 a3 = s16(s32(a2) + s32(q));
    wu16(verts + 0x14a12, 0xea84);
    wu16(verts + 0x149fe, u16(s16(s32(a) + s32(q))));
    wu16(verts + 0x149ea, u16(a2));
    wu16(verts + 0x149d6, 0xea84);
    std::memcpy(verts + u32(i0) * 0x14, verts + 0x14938, 0x14);
    wu16(rp(obj + 0x5c) + 0xe, i0);
    wu16(rp(obj + 0x5c) + 0x18, i0);
    wu16(verts + u32(i0) * 0x14 + 0x12, u16(a3));
    u8* tac = rp(obj + 0xac);
    const u16 i1 = ru16(tac + 4);
    fill_1080(tac, ru16(obj + 0xaa));
    const u16 src = ru16(rp(obj + 0x54) + 0x18);
    std::memcpy(verts + u32(i1) * 0x14, verts + u32(src) * 0x14, 0x14);
    wu16(rp(obj + 0x54) + 0x18, i1);
    wu16(rp(obj + 0x54) + 0x22, i1);
    wu16(verts + u32(i1) * 0x14 + 0x12, u16(s16(s32(q) + s32(a3))));
    u8* code = rp(flp->p7.get() + 0x14) + 0x6c;
    flp_patch_jump(code, 0x1743, 0x15b0);
    flp_patch_jump(code, 0x19da, 0x18ae);
    flp_patch_jump(code, 0x1969, 0x198b);
    flp_patch_jump(code, 0x1b20, 0x1a46);
    flp_patch_jump(code, 0x1a69, 0x1ab8);
    code = rp(flp->p7.get() + 0x14) + 0x78;
    flp_patch_jump(code, 0x1436, 0x167d);
    flp_patch_jump(code, 0x179b, 0x1828);
    flp_patch_jump(code, 0x1933, 0x1a11);
    flp_patch_jump(code, 0x1a30, 0x1a7f);
}

void patch_shell(FlpMovie* flp) {
    u8* verts = flp->p8.get();
    const s16 a = s16(s32(s16(ru16(verts + 0x4626))) + 0x2ee);
    wu16(verts + 0x4626, u16(a));
    const s16 b = s16(s32(ru16(verts + 0x4586)) - 0x2ee);
    const s32 diff = s32(b) - s32(a);
    const s16 q = s16(diff / 4);
    wu16(verts + 0x4662, u16(a));
    const s16 a2 = s16(s32(q) + s32(a) + s32(q));
    const s16 a3 = s16(s32(q) + s32(a2));
    wu16(verts + 0x468a, u16(a));
    wu16(verts + 0x46b2, u16(a));
    wu16(verts + 0x46da, u16(a));
    wu16(verts + 0x4702, u16(a));
    wu16(verts + 0x4716, u16(a));
    wu16(verts + 0x472a, u16(a));
    wu16(verts + 0x45fe, 0xea84);
    wu16(verts + 0x464e, 0xea84);
    wu16(verts + 0x4676, 0xea84);
    wu16(verts + 0x469e, 0xea84);
    wu16(verts + 0x46c6, 0xea84);
    wu16(verts + 0x46ee, 0xea84);
    wu16(verts + 0x4612, 0xea84);
    wu16(verts + 0x45ea, u16(s16(s32(a) + s32(q))));
    wu16(verts + 0x45d6, u16(a2));
    wu16(verts + 0x45c2, 0xea84);
    wu16(verts + 0x45ae, u16(a3));
    wu16(verts + 0x459a, 0xea84);
    wu16(verts + 0x4586, u16(s16(s32(q) + s32(a3))));
    u8* code = rp(flp->p7.get() + 0x14) + 0x84;
    flp_patch_jump(code, 0x309, 0x1a5);
    flp_patch_jump(code, 0x687, 0x5a8);
    flp_patch_jump(code, 0x634, 0x648);
    flp_patch_jump(code, 0x901, 0x83d);
    flp_patch_jump(code, 0x856, 0x891);
    code = rp(flp->p7.get() + 0x14) + 0x90;
    flp_patch_jump(code, 0xdc, 0x287);
    flp_patch_jump(code, 0x3a1, 0x6b2);
    flp_patch_jump(code, 0x77a, 0x840);
    flp_patch_jump(code, 0x855, 0x890);
}

// ---------------------------------------------------------------- PC: the Options list's PC rows
// (PC code, no PS3 counterpart; see src/engine/engine/pc_options.cpp.) FLP_Shell keeps the PS2's nine Options rows
// instead of the PS3's five (patch_shell is not applied) and the rows the PS3 hid become PC settings:
//   Full Screen (WideScreen, always full on PC) -> "VSync:", Progressive Scan -> "Anti-Aliasing:", Soften ->
//   "Unlock FPS:", Sound Mode -> "Resolution:" (Mono / Stereo / Surround -> 1440p / 4K / 720p, the render
//   resolution), Vibration -> the controller's motors.
// Their actions' texts are renamed in place to PC names of the same length (GOW1 actions are SWF records with the
// texts inline), and Progressive Scan's turn-on sets the PC variable instead of going to the PS2's "is the picture
// right?" frame. Soften's lock (on while Progressive Scan is on) keeps reading the game's own word, always off.

// the root clip's action k's first block: +0 u32 its length, +4 the code
u8* root_action_block(FlpMovie* flp, u32 k) { return rp(rp(flp->p7.get() + 0x14) + k * 0xc + 4); }

u32 swf_op_size(const u8* p) { return p[0] < 0x80 ? 1u : 3u + (u32(p[1]) | u32(p[2]) << 8); }

// every one-text push of `from` in the code renamed `to` (the same length), except the pushes at `keep`
void rename_pushes(u8* code, const char* from, const char* to, std::initializer_list<u32> keep = {}) {
    const size_t n = std::strlen(from);
    for (u32 o = 0; code[o]; o += swf_op_size(code + o)) {
        if (code[o] != 0x96 || code[o + 3] != 0 || swf_op_size(code + o) != 5 + n) continue;
        if (std::strcmp(reinterpret_cast<const char*>(code + o + 4), from) != 0) continue;
        bool skip = false;
        for (u32 k : keep) skip |= k == o;
        if (!skip) std::memcpy(code + o + 4, to, n);
    }
}

// the block's code with the `del` bytes at `at` replaced by `ins`, its jumps and branches moved to match (a new
// copy on the current heap; the block points at it)
void swf_splice(u8* block, u32 at, u32 del, const u8* ins, u32 n) {
    const u8* code = rp(block + 4);
    const u32 len = ru32(block);
    auto map = [&](u32 o) { return o <= at ? o : o >= at + del ? o - del + n : at; };
    u8* out = static_cast<u8*>(mem::heap_alloc(mem::heap_current(), len - del + n, 0x10));
    std::memcpy(out, code, at);
    std::memcpy(out + at, ins, n);
    std::memcpy(out + at + n, code + at + del, len - at - del);
    for (u32 o = 0; o < len && code[o]; o += swf_op_size(code + o)) {
        if ((code[o] != 0x99 && code[o] != 0x9d) || (o >= at && o < at + del)) continue;
        const s32 t = s32(o + 5) + s32(s16(u16(code[o + 3] | code[o + 4] << 8)));
        const s32 off = s32(map(u32(t))) - s32(map(o) + 5);
        out[map(o) + 3] = u8(off);
        out[map(o) + 4] = u8(u32(off) >> 8);
    }
    *reinterpret_cast<be<u32>*>(block) = len - del + n;
    wp(block + 4, out);
}

bool patch_pc_shell(FlpMovie* flp) {
    // checked: Progressive Scan's turn-on ends "gotoFrame 21; play" at +0x2de in the change actions 13 / 14
    static const u8 kTurnOn[6] = {0x81, 2, 0, 21, 0, 0x06};
    for (u32 k : {13u, 14u})
        if (ru32(root_action_block(flp, k)) < 0x2e4 || std::memcmp(rp(root_action_block(flp, k) + 4) + 0x2de, kTurnOn, 6) != 0)
            return false;
    for (u32 k : {7u, 11u, 12u, 13u, 14u}) {   // 7 shows the list, 11 / 12 move up / down, 13 / 14 change a value
        u8* c = rp(root_action_block(flp, k) + 4);
        if (k == 7) rename_pushes(c, "PS2_ProgressiveScan", "PS2_PC_AntiAliasing", {0x274});
        if (k >= 13) rename_pushes(c, "PS2_ProgressiveScan", "PS2_PC_AntiAliasing", {0x31d});
        rename_pushes(c, "_level0/:ProgressiveScan", "_level0/:PS2_PC_AntiAl_B");
        rename_pushes(c, "PS2_WideScreen", "PS2_PC_VSync_A");
        rename_pushes(c, "_level0/:PS2_WideScreen", "_level0/:PS2_PC_VSync_A");
        rename_pushes(c, "PS2_DeFlicker", "PS2_PC_Unlock");
        rename_pushes(c, "PS2_SoundMode", "PS2_PC_ResScl");
        rename_pushes(c, "PS2_Vibration", "PS2_PC_Vibrat");
        rename_pushes(c, "_level0/:PS2_Vibration", "_level0/:PS2_PC_Vibrat");
        rename_pushes(c, "_Level0/:PS2_Vibration", "_Level0/:PS2_PC_Vibrat");
    }
    static const char kSet[] = "\x96\x18\x00\x00PS2_PC_AntiAliasing\x00\x00" "1\x00\x1d";   // push name, "1"; setVariable
    for (u32 k : {13u, 14u}) swf_splice(root_action_block(flp, k), 0x2de, 6, reinterpret_cast<const u8*>(kSet), sizeof kSet - 1);
    return true;
}

// FLP_HUD's pause Options the same way: 15 / 16 / 17 / 18 are the Full Screen / Soften / Vibration / Progressive Scan
// changes, 11 / 12 change Sound Mode, clip 233's action 5 shows the values. Progressive Scan's turn-on sets the PC variable instead of
// going to the PS2's "is the picture right?" frames. The Soften lock keeps reading the game's own word, always off.
bool patch_pc_hud(FlpMovie* flp) {
    if (u32(flp->n6) <= 233) return false;
    u8* shown = rp(rp(flp->p6.get() + 233 * 0x18 + 0x14) + 5 * 0xc + 4);
    u8* turn_on = root_action_block(flp, 18);
    // checked: Progressive Scan's turn-on ends "setTarget '/PauseMenu'; gotoLabel 'ProgressiveFailsafe'; setTarget ''"
    const u8* c18 = rp(turn_on + 4);
    if (ru32(turn_on) != 0x14a || c18[0x120] != 0x8b || c18[0x12e] != 0x8c ||
        std::strcmp(reinterpret_cast<const char*>(c18 + 0x131), "ProgressiveFailsafe") != 0 || c18[0x149] != 0)
        return false;
    if (ru32(shown) < 0x579 || std::strcmp(reinterpret_cast<const char*>(rp(shown + 4) + 0x194), "PS2_ProgressiveScan") != 0)
        return false;
    for (u32 k : {11u, 12u, 15u, 16u, 17u, 18u}) {
        u8* c = rp(root_action_block(flp, k) + 4);
        rename_pushes(c, "PS2_WideScreen", "PS2_PC_VSync_A");
        if (k == 18) rename_pushes(c, "PS2_ProgressiveScan", "PS2_PC_AntiAliasing");
        rename_pushes(c, "PS2_DeFlicker", "PS2_PC_Unlock");
        rename_pushes(c, "PS2_SoundMode", "PS2_PC_ResScl");
        rename_pushes(c, "PS2_Vibration", "PS2_PC_Vibrat");
    }
    u8* c = rp(shown + 4);
    rename_pushes(c, "PS2_ProgressiveScan", "PS2_PC_AntiAliasing", {0x245});
    rename_pushes(c, "PS2_DeFlicker", "PS2_PC_Unlock");
    rename_pushes(c, "PS2_SoundMode", "PS2_PC_ResScl");
    rename_pushes(c, "_level0/:PS2_Vibration", "_level0/:PS2_PC_Vibrat");
    rename_pushes(c, "_Level0/:PS2_WideScreen", "_Level0/:PS2_PC_VSync_A");
    static const char kSet[] = "\x96\x18\x00\x00PS2_PC_AntiAliasing\x00\x00" "1\x00\x1d";   // push name, "1"; setVariable
    swf_splice(turn_on, 0x120, 0x29, reinterpret_cast<const u8*>(kSet), sizeof kSet - 1);
    return true;
}

struct FlpBind {
    be<u16> index;            // 0x00 into flp->p3
    be<u16> _02;
    bep<const char> name1;    // 0x04
    bep<const char> name2;    // 0x08
    bep<const char> name3;    // 0x0c
    be<s16> ov[2];            // 0x10
    be<s16> extra1[2];        // 0x14
    be<s16> extra2[2];        // 0x18
    u8 code[0x200];           // 0x1c rewritten actions
};
GOWC_SIZE(FlpBind, 0x21c);

FlpBind g_hud_binds[] = {   // @gow1 0052d08c
    {29, 0, " Select a file to load", nullptr, nullptr, {0, 0}, {0, 0}, {0, 0}, {}},
    {30, 0, "Select a file to save", nullptr, nullptr, {0, 0}, {0, 0}, {0, 0}, {}},
    {31, 0, "", nullptr, nullptr, {0, 0}, {0, 0}, {0, 0}, {}},
    {32, 0, "", nullptr, nullptr, {0, 0}, {0, 0}, {0, 0}, {}},
    {33, 0, "Error saving file.", nullptr, nullptr, {2395, 269}, {0, 0}, {0, 0}, {}},
    {35, 0, "Saving data.", nullptr, nullptr, {2906, 269}, {0, 0}, {0, 0}, {}},
    {36, 0, "", nullptr, nullptr, {0, 0}, {0, 0}, {0, 0}, {}},
    {37, 0, "Please do not turn off the", "system when the HDD access", "indicator light is on.", {512, -1267}, {320, -755}, {1056, -243}, {}},
    {38, 0, "Create save data?", nullptr, nullptr, {2320, 269}, {0, 0}, {0, 0}, {}},
    {39, 0, "Overwrite save data?", nullptr, nullptr, {2052, 275}, {0, 0}, {0, 0}, {}},
    {40, 0, "There is no save data", nullptr, nullptr, {2292, 0}, {0, 0}, {0, 0}, {}},
    {42, 0, "Error loading file.", nullptr, nullptr, {2154, 269}, {0, 0}, {0, 0}, {}},
    {43, 0, "Loading... please wait.", nullptr, nullptr, {0, 0}, {0, 0}, {0, 0}, {}},
    {44, 0, "Load save data?", nullptr, nullptr, {0, 0}, {0, 0}, {0, 0}, {}},
    {73, 0, "Full Screen", nullptr, nullptr, {0, 0}, {0, 0}, {0, 0}, {}},
    {191, 0, "Please connect a controller", nullptr, nullptr, {0, 0}, {0, 0}, {0, 0}, {}},
    {193, 0, "Please connect a controller", nullptr, nullptr, {0, 0}, {0, 0}, {0, 0}, {}},
    {194, 0, "Controller has been disconnected.", nullptr, nullptr, {263, 359}, {0, 0}, {0, 0}, {}},
};

FlpBind g_shell_binds[] = {   // @gow1 0052f684
    {9, 0, "Please connect a controller", nullptr, nullptr, {0, 0}, {0, 0}, {0, 0}, {}},
    {10, 0, "Controller has been disconnected.", nullptr, nullptr, {263, 359}, {0, 0}, {0, 0}, {}},
    {11, 0, "Please connect a controller.", nullptr, nullptr, {0, 0}, {0, 0}, {0, 0}, {}},
    {27, 0, "Full Screen", nullptr, nullptr, {0, 0}, {0, 0}, {0, 0}, {}},
    {62, 0, "", nullptr, nullptr, {0, 0}, {0, 0}, {0, 0}, {}},
    {63, 0, " Select a file to load", nullptr, nullptr, {0, 0}, {0, 0}, {0, 0}, {}},
    {68, 0, "Error saving file.", nullptr, nullptr, {2395, 299}, {0, 0}, {0, 0}, {}},
    {70, 0, "Please do not turn off the", "system when the HDD access", "indicator light is on.", {512, -1267}, {320, -755}, {1056, -243}, {}},
    {71, 0, "", nullptr, nullptr, {0, 0}, {0, 0}, {0, 0}, {}},
    {72, 0, "", nullptr, nullptr, {0, 0}, {0, 0}, {0, 0}, {}},
    {73, 0, "Create save data?", nullptr, nullptr, {2320, 269}, {0, 0}, {0, 0}, {}},
    {74, 0, "Overwrite save data?", nullptr, nullptr, {2052, 275}, {0, 0}, {0, 0}, {}},
    {75, 0, "There is no save data.", nullptr, nullptr, {2292, 0}, {0, 0}, {0, 0}, {}},
    {77, 0, "Error loading file.", nullptr, nullptr, {2395, 269}, {0, 0}, {0, 0}, {}},
    {78, 0, "Loading... please wait.", nullptr, nullptr, {0, 0}, {0, 0}, {0, 0}, {}},
};

// PC: the PC rows' labels and Resolution's values (Sound Mode's Mono / Stereo / Surround) (issue #85: the values are bound
// with the labels the row has at the time, res_bind below)
FlpBind g_shell_pc_binds[] = {
    {27, 0, "VSync:", nullptr, nullptr, {0, 0}, {0, 0}, {0, 0}, {}},
    {23, 0, "Anti-Aliasing:", nullptr, nullptr, {0, 0}, {0, 0}, {0, 0}, {}},
    {26, 0, "Unlock FPS:", nullptr, nullptr, {0, 0}, {0, 0}, {0, 0}, {}},
    {17, 0, "Resolution:", nullptr, nullptr, {0, 0}, {0, 0}, {0, 0}, {}},
    {18, 0, "1440p", nullptr, nullptr, {0, 0}, {0, 0}, {0, 0}, {}},
    {19, 0, "4K", nullptr, nullptr, {0, 0}, {0, 0}, {0, 0}, {}},
    {20, 0, "720p", nullptr, nullptr, {0, 0}, {0, 0}, {0, 0}, {}},
};

// PC: the same in the pause Options (Full Screen, Progressive Scan, Soften, Sound Mode and its values)
FlpBind g_hud_pc_binds[] = {
    {73, 0, "VSync:", nullptr, nullptr, {0, 0}, {0, 0}, {0, 0}, {}},
    {72, 0, "Anti-Aliasing:", nullptr, nullptr, {0, 0}, {0, 0}, {0, 0}, {}},
    {69, 0, "Unlock FPS:", nullptr, nullptr, {0, 0}, {0, 0}, {0, 0}, {}},
    {63, 0, "Resolution:", nullptr, nullptr, {0, 0}, {0, 0}, {0, 0}, {}},
    {64, 0, "1440p", nullptr, nullptr, {0, 0}, {0, 0}, {0, 0}, {}},
    {65, 0, "4K", nullptr, nullptr, {0, 0}, {0, 0}, {0, 0}, {}},
    {66, 0, "720p", nullptr, nullptr, {0, 0}, {0, 0}, {0, 0}, {}},
};

void wle16(u8* p, u16 v) {
    p[0] = u8(v);
    p[1] = u8(v >> 8);
}

// @gow1 0017b660
u8* flp_put_char(u32 c, u8* dst, s32 scale, u8* p2) {
    const u16 width = u16(g_0052b298[c & 0xff]);
    const s64 prod = s64(s32(width)) * s64(scale);
    const u16 glyph = ru16(rp(p2 + 0x1c) + (c & 0xff) * 2);
    wle16(dst, glyph);
    dst[2] = u8(u64(prod) >> 16);
    dst[3] = u8(u64(prod) >> 24);
    return dst + 4;
}

// @gow1 00180ec8
u8* flp_put_string(u8* dst, const char* s, s32 scale, u8* p2) {
    *dst++ = u8(std::strlen(s));
    while (*s) {
        dst = flp_put_char(u8(*s), dst, scale, p2);
        s++;
    }
    return dst;
}

// @gow1 0017b260
u8* flp_put_extra(u8* dst, const be<s16>* v) {
    const u32 bit = s16(v[0]) != 0 ? 2u : 0u;
    if (s16(v[1]) == 0) {
        if (!bit) return dst;
        *dst = u8(bit | 0x80);
        dst[1] = u8(s16(v[0]));
        dst[2] = u8(u16(s16(v[0])) >> 8);
        return dst + 3;
    }
    *dst = u8(bit | 0x81);
    u8* p = dst + 1;
    if (bit) {
        p[0] = u8(s16(v[0]));
        p[1] = u8(u16(s16(v[0])) >> 8);
        p += 2;
    }
    p[0] = u8(s16(v[1]));
    p[1] = u8(u16(s16(v[1])) >> 8);
    return p + 2;
}

// @gow1 0017b340
u8* flp_copy_op(u8* src, u8** dst_io, s32* scale, FlpMovie* flp, const be<s16>* ov) {
    u8* dst = *dst_io;
    u8 flags = *src++;
    *dst++ = flags;
    if (s16(ov[0])) flags |= 2;
    if (s16(ov[1])) flags |= 1;
    u8* p2 = nullptr;
    if (flags & 8) {
        dst[0] = src[0];
        dst[1] = src[1];
        const u16 idx = u16(src[0]) | (u16(src[1]) << 8);
        const u16 sel = ru16(flp->p0.get() + u32(idx) * 4 + 2);
        p2 = flp->p2.get() + u32(sel) * 0x24;
        dst[2] = src[2];
        dst[3] = src[3];
        dst += 4;
        src += 4;
    }
    if (flags & 4) {
        dst[0] = src[0];
        dst[1] = src[1];
        dst[2] = src[2];
        dst[3] = src[3];
        dst += 4;
        src += 4;
    }
    if (flags & 2) {
        if (!s16(ov[0])) {
            dst[0] = src[0];
            dst[1] = src[1];
        } else {
            wle16(dst, u16(s16(ov[0])));
        }
        dst += 2;
        src += 2;
    }
    if (flags & 1) {
        if (!s16(ov[1])) {
            dst[0] = src[0];
            dst[1] = src[1];
        } else {
            wle16(dst, u16(s16(ov[1])));
        }
        dst += 2;
        src += 2;
    }
    const u16 want = u16(src[1]) | (u16(src[2]) << 8);
    u8 found = 0x3f;
    u8* glyphs = rp(p2 + 0x1c);
    for (u32 i = 0; i < 256; ++i) {
        if (ru16(glyphs + i * 2) == want) found = u8(i);
    }
    const u16 num = u16(src[3]) | (u16(src[4]) << 8);
    *scale = s32(u32(num) << 16) / s32(u32(u16(g_0052b298[found])));
    *dst_io = dst;
    return p2;
}

// @gow1 00180f64
void flp_bind(FlpBind* b, FlpMovie* flp) {
    u8* e = flp->p3.get() + u16(b->index) * 0x24;
    u8* dst = b->code;
    s32 scale = 0;
    u8* p2 = flp_copy_op(rp(e + 0x18), &dst, &scale, flp, b->ov);
    dst = flp_put_string(dst, b->name1.get(), scale, p2);
    if (b->name2.get()) {
        dst = flp_put_extra(dst, b->extra1);
        dst = flp_put_string(dst, b->name2.get(), scale, p2);
        if (b->name3.get()) {
            dst = flp_put_extra(dst, b->extra2);
            dst = flp_put_string(dst, b->name3.get(), scale, p2);
        }
    }
    *dst = 0;
    wp(e + 0x18, b->code);
    *reinterpret_cast<be<u32>*>(e + 0x14) = u32(dst - b->code);
}

// (PC) a text record's x (null: it has none) and its first line's width (the glyphs' advances)
u8* text_x(u8* c) { return c[0] & 2 ? c + 1 + (c[0] & 8 ? 4 : 0) + (c[0] & 4 ? 4 : 0) : nullptr; }
s32 text_width(u8* c) {
    u8* q = c + 1 + (c[0] & 8 ? 4 : 0) + (c[0] & 4 ? 4 : 0) + (c[0] & 2 ? 2 : 0) + (c[0] & 1 ? 2 : 0);
    s32 w = 0;
    for (u32 i = 0, n = *q++; i < n; ++i) w += s32(u16(q[i * 4 + 2] | q[i * 4 + 3] << 8));
    return w;
}
// (PC) flp_bind with the new text ending where the old one did. The width table has no widths for '7' and '9'
// (no PS2 text bound here used them), so they get ones like their neighbours' first ("720p" drew as "20p").
void flp_bind_right(FlpBind* b, FlpMovie* flp) {
    if (u16(g_0052b298['7']) == 0) g_0052b298['7'] = u16(0xd5);
    if (u16(g_0052b298['9']) == 0) g_0052b298['9'] = u16(0xe5);
    u8* e = flp->p3.get() + u16(b->index) * 0x24;
    const s32 old_w = text_width(rp(e + 0x18));
    flp_bind(b, flp);
    u8* c = rp(e + 0x18);
    if (u8* x = text_x(c)) {
        const s32 nx = s32(s16(u16(x[0] | x[1] << 8))) + old_w - text_width(c);
        x[0] = u8(nx);
        x[1] = u8(u32(nx) >> 8);
    }
}

// (issue #85) the Resolution values' binds (g_*_pc_binds[4..6]: Mono, Stereo, Surround, the row's frames 1, 2 and 0),
// bound with the labels engine/pc_options.cpp gives those frames, and bound again when the labels change (a press on
// the row or PC Settings: pc_res_label_drawn), each time from the record the movie had before the PC bind
struct PcResBinds {
    FlpBind* binds;
    u32 movie = 0;                    // the movie they are bound in (0: none)
    u32 gen = 0;                      // the labels' number they were bound with
    u32 text[3] = {}, len[3] = {};    // the records' texts before the PC bind
};
constexpr s32 kResFrame[3] = {1, 2, 0};
PcResBinds g_res_shell{g_shell_pc_binds + 4}, g_res_hud{g_hud_pc_binds + 4};

// (issue #85) the font's '8' sits at the left of its width (it touched a '0' before it: "1080p"): a ninth of its
// advance moved to the glyph before it, so it sits as the other digits do (the text's width stays)
void space_eights(u8* c, const char* text) {
    u8* q = c + 1 + (c[0] & 8 ? 4 : 0) + (c[0] & 4 ? 4 : 0) + (c[0] & 2 ? 2 : 0) + (c[0] & 1 ? 2 : 0);
    const u32 n = *q++;
    for (u32 i = 1; i < n && text[i]; ++i) {
        if (text[i] != '8') continue;
        u8* a = q + (i - 1) * 4 + 2;
        u8* b = q + i * 4 + 2;
        const u32 eight = u32(b[0] | b[1] << 8), d = eight / 9;
        const u32 before = u32(a[0] | a[1] << 8) + d;
        a[0] = u8(before), a[1] = u8(before >> 8);
        b[0] = u8(eight - d), b[1] = u8((eight - d) >> 8);
    }
}

void res_bind(PcResBinds& r, FlpMovie* flp, bool first) {
    for (u32 k = 0; k < 3; ++k) {
        FlpBind& b = r.binds[k];
        u8* e = flp->p3.get() + u16(b.index) * 0x24;
        if (first) {
            r.text[k] = ru32(e + 0x18);
            r.len[k] = ru32(e + 0x14);
        } else {
            *reinterpret_cast<be<u32>*>(e + 0x18) = r.text[k];
            *reinterpret_cast<be<u32>*>(e + 0x14) = r.len[k];
        }
        const char* label = pc_res_label(kResFrame[k]);
        b.name1 = label;
        flp_bind_right(&b, flp);
        space_eights(rp(e + 0x18), label);
    }
    r.movie = addr_of(flp);
    r.gen = pc_res_label_gen();
}

// ---------------------------------------------------------------- PC: the Options lists' "Controls" row
// (PC code, no PS3 counterpart; PC controls.) Both Options lists, FLP_Shell's (the main menu; its rows are in
// the root clip) and FLP_HUD's (the pause menu; rows in the "PauseMenu" clip), get a tenth row "Controls" under
// "Controller Display". It opens the PC controls screen (platform/pc_menu.h):
//  - the row is a copy of Controller Display's clip (the same font, colours and On / Off animation) with its own text,
//    placed on the same frames under the name "PCControls"; the ten rows are spread evenly over about the space the nine
//    had (each moved placement gets a new matrix, as the old ones can be shared with other objects);
//  - its actions are the movie's own kind of code, spliced in front of the state chains of the list's handlers, with
//    state 11 (unused by the games): up goes Vibration (8) -> Controls (11) -> Controller Display (7), down the other
//    way, and the button hints change as on Controller Display. Cross on it plays the select sound and sets
//    "PS2_PC_Controls"; engine/pc_options.cpp answers that by opening the controls screen over the menu, which stays
//    as it was (its own Esc / B closes it; pc_menu keeps the game's pad idle until everything is let go).
// The movie is checked first; if it is not laid out as expected nothing is changed (the list keeps its nine rows).

struct PcControlsList {
    const char* clip;           // the clip of the rows, by its instance name in the root (null: the root itself)
    const char* var;            // the list's state variable as its handlers name it
    const char* up_label;       // the root frames whose actions move the selection up / down
    const char* down_label;
    u16 cross_flags;            // the cross button condition's flags (5: on press, 9: on release)
    const char* rows;           // the rows' target path in the handlers ("" / "/PauseMenu/")
    const char* hints;          // the button hints' path ("/" / "/PauseMenu/")
    const char* config_var;     // (pause menu) down from Controller Display only while this is 0 (its screen is not up)
    s16 first_y, step;          // the ten rows' places (twips, in the clip)
};

const PcControlsList kShellControls = {nullptr, "_level0/:ShellOptions_State", "OptionsUp", "OptionsDown", 5, "", "/",
                                       nullptr, 1800, 650};
const PcControlsList kHudControls = {"PauseMenu", "PauseOptions_State", "PressUp", "PressDown", 9, "/PauseMenu/",
                                     "/PauseMenu/", "_level0/:PauseConfig_State", -3000, 650};

// the ten rows from the top; the new one is "PCControls"
const char* const kPcRows[10] = {"WideScreen", "ProgressiveScan", "Deflicker", "MusicVolume", "SFXVolume", "SoundMode",
                                 "Controller", "PCControls", "Vibration", "Return"};

// ---------------------------------------------------------------- PC: the Controller Display follows the preset
// (PC code, no PS3 counterpart; PC feature, platform/pc_camera.h.) The controller diagram in the Options lists labels
// the sticks, L1, Select and Start; the controller presets (settings.ini ControlPreset) change what some do, and
// pc_camera::diagram_label says what those labels read instead. A static text is recognised by its letters the first
// time it is drawn (whichever copy of the movie draws it); each other text a label needs is made once on first use
// (flp_bind on its own record, kept in a lasting arena block, the movie's text put back) and each draw picks one
// (pc_stick_label_drawn, from flash_text_update). The right stick's label also tells pc_camera the screen is up.
void flp_bind_centre(FlpBind* b, FlpMovie* flp);   // (below)
namespace {
struct PcLabelAlt {
    const char* text = nullptr;
    u8* code = nullptr;
    u32 len = 0;
};
struct PcLabel {
    u8* classic = nullptr;          // the movie's own text and length
    u32 classic_len = 0;
    int kind = -1;                  // pc_camera::Label (-1: not a label of the diagram)
    PcLabelAlt alt[10];
    int n_alt = 0;
};
std::unordered_map<const u8*, PcLabel> g_pc_labels;   // by the text's p3 record

// a text record's letters (each glyph back to its character through its font's table; the runs joined by '|')
std::string text_letters(FlpMovie* flp, const u8* c, u32 len) {
    std::string out;
    const u8* end = c + len;
    u8* table = nullptr;
    while (c < end && *c) {
        const u8 f = *c++;
        if (f & 8) {
            const u16 idx = u16(c[0]) | u16(c[1]) << 8;
            table = rp(flp->p2.get() + u32(ru16(flp->p0.get() + u32(idx) * 4 + 2)) * 0x24 + 0x1c);
            c += 4;
        }
        if (f & 4) c += 4;
        if (f & 2) c += 2;
        if (f & 1) c += 2;
        if (c >= end) break;
        const u32 n = *c++;
        for (u32 g = 0; g < n && c + 4 <= end; ++g, c += 4) {
            const u16 want = u16(c[0]) | u16(c[1]) << 8;
            char ch = '?';
            for (u32 k = 0; table && k < 256; ++k)
                if (ru16(table + k * 2) == want) ch = char(k);
            out += ch;
        }
        if (!out.empty() && out.size() < 64) out += '|';
    }
    return out;
}

constexpr int kRenameControls = 100;   // the Options lists' "Controller Display" row: now the Controls page

int label_kind(const std::string& t) {
    namespace pc = platform::pc_camera;
    if (t == "Roll/Evade|" || t == "Roll / Evade|") return pc::kLabelRightStick;
    if (t == "Walk / Run|") return pc::kLabelLeftStick;
    if (t == "Block|") return pc::kLabelL1;
    if (t == "Pause|") return pc::kLabelSelect;
    if (t == "Menus|") return pc::kLabelStart;
    if (t == "Heavy Attack|") return pc::kLabelTriangle;
    if (t == "Grab|") return pc::kLabelCircle;
    if (t == "Jump|") return pc::kLabelCross;
    if (t == "Normal Attack|") return pc::kLabelSquare;
    if (t == "Action / Interact|") return pc::kLabelR1;
    if (t == "Use Magic|") return pc::kLabelL2;
    if (t == "Controller Display|") return kRenameControls;
    return -1;
}
}  // namespace
}  // namespace (called from flash_text.cpp)

// (each static text's draw, before it reads its text) the diagram's labels show the preset's text
void pc_stick_label_drawn(const u8* entry, FlpMovie* flp) {
    namespace pc = platform::pc_camera;
    if (!flp || !flp->p3.get()) return;
    u8* e = const_cast<u8*>(entry);
    u8* cur = rp(e + 0x18);
    auto it = g_pc_labels.find(entry);
    bool known = it != g_pc_labels.end() && cur == it->second.classic;
    if (it != g_pc_labels.end() && !known)
        for (int a = 0; a < it->second.n_alt; ++a) known |= cur == it->second.alt[a].code;
    if (!known) {
        // (first seen, or the memory now holds another movie's text)
        PcLabel l;
        l.classic = cur;
        l.classic_len = ru32(e + 0x14);
        if (cur && e >= flp->p3.get()) {
            const u32 off = u32(e - flp->p3.get());
            if (off % 0x24 == 0 && off / 0x24 < u32(flp->n3)) l.kind = label_kind(text_letters(flp, cur, l.classic_len));
        }
        it = g_pc_labels.insert_or_assign(entry, l).first;
    }
    PcLabel& l = it->second;
    if (l.kind < 0) return;
    const bool rename = l.kind == kRenameControls;
    if (l.kind == pc::kLabelRightStick) pc::note_controller_screen(1);
    const char* want = rename ? "Controls" : pc::diagram_label(pc::Label(l.kind), false);
    u8* code = l.classic;
    u32 len = l.classic_len;
    if (want) {
        PcLabelAlt* alt = nullptr;
        for (int a = 0; a < l.n_alt; ++a)
            if (std::strcmp(l.alt[a].text, want) == 0) alt = &l.alt[a];
        if (!alt && l.n_alt < 10) {
            // (a lasting block in the 32-bit space: the movie keeps a 32-bit pointer to the text; zeroed, then
            // filled; one per label and text the movies ever show)
            auto* b = static_cast<FlpBind*>(arena::alloc_block(sizeof(FlpBind), 16));
            b->index = u16((e - flp->p3.get()) / 0x24);
            b->name1 = want;
            wp(e + 0x18, l.classic);
            *reinterpret_cast<be<u32>*>(e + 0x14) = l.classic_len;
            // (the labels left of the controller end at their lines: a longer text keeps that end)
            const bool right = l.kind == pc::kLabelL1 || l.kind == pc::kLabelL2 || l.kind == pc::kLabelLeftStick ||
                               l.kind == pc::kLabelSelect;
            if (rename) flp_bind_centre(b, flp);   // (a menu row: centred, not highlighted)
            else if (right) flp_bind_right(b, flp);
            else flp_bind(b, flp);
            alt = &l.alt[l.n_alt++];
            alt->text = want;
            alt->code = rp(e + 0x18);
            alt->len = ru32(e + 0x14);
            // highlighted: the style record's colour (bit 2: b g r a after the font's 4 bytes, as flash_text_update
            // reads them) set to the highlight; a record without a colour of its own gets one (the bytes after the
            // font's moved up; the bind's code has room)
            u8* c = alt->code;
            const u32 at = 1 + (c[0] & 8 ? 4 : 0);
            if (!rename && !(c[0] & 4) && alt->len + 4 <= sizeof b->code) {
                std::memmove(c + at + 4, c + at, alt->len - at);
                c[0] = u8(c[0] | 4);
                c[at + 3] = 0xff;
                alt->len += 4;
            }
            if (!rename && (c[0] & 4)) c[at] = pc::kHighlight[2], c[at + 1] = pc::kHighlight[1], c[at + 2] = pc::kHighlight[0];
        }
        if (alt) code = alt->code, len = alt->len;
    }
    wp(e + 0x18, code);
    *reinterpret_cast<be<u32>*>(e + 0x14) = len;
}

// (issue #85, each static text's draw, before it reads its text) the Resolution values bound again when their labels
// changed
void pc_res_label_drawn(const u8* entry, FlpMovie* flp) {
    if (!flp || !flp->p3.get()) return;
    for (PcResBinds* r : {&g_res_shell, &g_res_hud}) {
        if (r->movie != addr_of(flp)) continue;
        const u32 off = addr_of(entry) - addr_of(flp->p3.get());
        bool ours = false;
        for (u32 k = 0; k < 3; ++k) ours |= off == u32(u16(r->binds[k].index)) * 0x24;
        if (!ours || r->gen == pc_res_label_gen()) return;
        for (u32 k = 0; k < 3; ++k)   // (only over its own binds: the records still hold them)
            if (rp(flp->p3.get() + u16(r->binds[k].index) * 0x24 + 0x18) != r->binds[k].code) {
                r->movie = 0;
                return;
            }
        res_bind(*r, flp, false);
        return;
    }
}

namespace {

FlpBind g_shell_controls_bind = {0, 0, "PC Settings", nullptr, nullptr, {0, 0}, {0, 0}, {0, 0}, {}};
FlpBind g_hud_controls_bind = {0, 0, "PC Settings", nullptr, nullptr, {0, 0}, {0, 0}, {0, 0}, {}};

// flp_bind with the new text centred where the old one was (a row's text is centred on its clip)
void flp_bind_centre(FlpBind* b, FlpMovie* flp) {
    u8* e = flp->p3.get() + u16(b->index) * 0x24;
    const s32 old_w = text_width(rp(e + 0x18));
    flp_bind(b, flp);
    u8* c = rp(e + 0x18);
    if (u8* x = text_x(c)) {
        const s32 nx = s32(s16(u16(x[0] | x[1] << 8))) + (old_w - text_width(c)) / 2;
        x[0] = u8(nx);
        x[1] = u8(u32(nx) >> 8);
    }
}

// zeroed movie memory (the movie's own arrays live in the 32-bit space)
u8* pc_alloc(u32 size) {
    auto* p = static_cast<u8*>(mem::heap_alloc(mem::heap_current(), size, 0x10));
    std::memset(p, 0, size);
    return p;
}

// the array `arr` (n elements of `stride` bytes) copied with room for `add` more; arr points at the copy. Returns the
// first new element. (The old array stays as it was: pointers into it read the same data.)
u8* pc_grow(bep<u8>& arr, u32 n, u32 stride, u32 add) {
    u8* q = pc_alloc((n + add) * stride);
    std::memcpy(q, arr.get(), n * stride);
    arr = q;
    return q + n * stride;
}

const char* movie_text(FlpMovie* flp, u16 off) {
    return off == 0xffff ? nullptr : reinterpret_cast<const char*>(flp->p10.get() + off);
}

bool place_named(FlpMovie* flp, const FlashPlace& p, const char* name) {
    const char* s = movie_text(flp, p.name);
    return s && std::strcmp(s, name) == 0;
}

// the first track of the clip with a placement named `name` (null: none)
FlashTrack* track_named(FlpMovie* flp, const FlashSpriteDef* def, const char* name) {
    for (u32 d = 0; d < u32(def->depths); ++d) {
        auto* t = const_cast<FlashTrack*>(&def->tracks.get()[d]);
        for (u32 i = 0; i < u32(t->count); ++i)
            if (place_named(flp, t->places.get()[i], name)) return t;
    }
    return nullptr;
}

// the character a track's first placement named `name` shows (0: none)
u16 named_chr(FlpMovie* flp, const FlashTrack* t, const char* name) {
    for (u32 i = 0; i < u32(t->count); ++i)
        if (place_named(flp, t->places.get()[i], name)) return t->places.get()[i].chr;
    return 0;
}

u16 chr_kind(FlpMovie* flp, u16 chr) { return ru16(flp->p0.get() + u32(chr) * 4); }
u16 chr_index(FlpMovie* flp, u16 chr) { return ru16(flp->p0.get() + u32(chr) * 4 + 2); }

// a placement's y in its clip (twips)
s16 place_y(FlpMovie* flp, const FlashPlace& p) {
    return u32(p.matrix) ? s16(ru16(flp->p8.get() + u32(p.matrix) * 0x14 + 0x12)) : s16(0);
}

// the root frame labelled `label`: its first action block (+0 the code's length, +4 the code), null: none
u8* labelled_block(FlpMovie* flp, const char* label) {
    auto* def = reinterpret_cast<const FlashSpriteDef*>(flp->p7.get());
    for (u32 k = 0; k < u32(def->labels); ++k) {
        const FlashFrameActions& a = def->actions.get()[k];
        const char* s = movie_text(flp, a.label);
        if (s && std::strcmp(s, label) == 0 && u32(a.count)) return a.list.get();
    }
    return nullptr;
}

// the offset of the code's first push of exactly `text` (0: none; no handler starts with it)
u32 first_push(const u8* code, const char* text) {
    const u32 n = u32(std::strlen(text));
    for (u32 o = 0; code[o]; o += swf_op_size(code + o)) {
        if (code[o] != 0x96 || swf_op_size(code + o) != 5 + n || code[o + 3] != 0) continue;
        if (std::strcmp(reinterpret_cast<const char*>(code + o + 4), text) == 0) return o;
    }
    return 0;
}

// the one button condition watching cross with `flags` whose code pushes `var` (its block: +0 the code's length, +4
// the code), null: none or more than one
u8* cross_block(FlpMovie* flp, u16 flags, const char* var) {
    u8* found = nullptr;
    for (u32 i = 0; i < u32(flp->n5); ++i) {
        u8* b = flp->p5.get() + i * 0xc;
        for (u32 j = 0; j < ru16(b + 8); ++j) {
            u8* c = rp(b + 4) + j * 0x10;
            if (ru32(c + 8) != 0x40 || ru16(c + 0xc) != flags || !rp(c + 4) || !first_push(rp(c + 4), var)) continue;
            if (found) return nullptr;
            found = c;
        }
    }
    return found;
}

// the code's insertion point for the new state blocks: its first push of the state variable (0: none), checked to
// end with the end op
u32 chain_start(const u8* block, const char* var) {
    if (!block || ru32(block) < 2) return 0;
    const u8* code = rp(const_cast<u8*>(block) + 4);
    if (code[ru32(block) - 1] != 0) return 0;
    return first_push(code, var);
}

// GOW1 action code (SWF records, texts inline) for the splices
struct SwfAsm {
    u8 b[0x400];
    u32 n = 0;
    void op(u8 o) { b[n++] = o; }
    void rec(u8 o, const void* d, u32 len) {
        b[n++] = o;
        b[n++] = u8(len);
        b[n++] = u8(len >> 8);
        std::memcpy(b + n, d, len);
        n += len;
    }
    void push(const char* s) {   // one text
        const u32 len = u32(std::strlen(s)) + 1;
        b[n++] = 0x96;
        b[n++] = u8(len + 1);
        b[n++] = u8((len + 1) >> 8);
        b[n++] = 0;
        std::memcpy(b + n, s, len);
        n += len;
    }
    void set(const char* var, const char* value) {   // var = value
        push(var);
        push(value);
        op(0x1d);
    }
    // setTarget path; gotoLabel label; play; setTarget '' (the rows' and hints' On / Off, as the handlers do them)
    void show(const std::string& path, const char* label) {
        rec(0x8b, path.c_str(), u32(path.size()) + 1);
        rec(0x8c, label, u32(std::strlen(label)) + 1);
        op(0x06);
        rec(0x8b, "", 1);
    }
    u32 branch(u8 o) {   // an if (0x9d) or jump (0x99), aimed by land()
        const u32 at = n;
        const u8 z[2] = {0, 0};
        rec(o, z, 2);
        return at;
    }
    void land(u32 at, u32 to) {
        const s32 off = s32(to) - s32(at + 5);
        b[at + 3] = u8(off);
        b[at + 4] = u8(u32(off) >> 8);
    }
    // "if (var == value) {": the branch past the block, aimed by land() at its end
    u32 if_is(const char* var, const char* value) {
        push(var);
        op(0x1c);
        push(value);
        op(0x0e);
        op(0x12);
        return branch(0x9d);
    }
};

// the assembled blocks put in front of the code at `at`, their jumps `ends` aimed at the code's end op (the jumps the
// old code makes keep their targets: swf_splice)
void splice_blocks(u8* block, u32 at, SwfAsm& a, const u32* ends, u32 n_ends) {
    const u32 len = ru32(block);
    for (u32 i = 0; i < n_ends; ++i) a.land(ends[i], len - 1 + a.n - at);
    swf_splice(block, at, 0, a.b, a.n);
}

bool add_controls_row(FlpMovie* flp, const PcControlsList& L, FlpBind* bind) {
    // ---- checks
    auto* root = reinterpret_cast<FlashSpriteDef*>(flp->p7.get());
    s32 clip = -1;   // the rows' clip in p6 (-1: the root)
    if (L.clip) {
        const FlashTrack* t = track_named(flp, root, L.clip);
        const u16 c = t ? named_chr(flp, t, L.clip) : 0;
        if (!c || chr_kind(flp, c) != 7 || chr_index(flp, c) >= u32(flp->n6)) return false;
        clip = chr_index(flp, c);
    }
    auto list_def = [&] {
        return clip < 0 ? root : reinterpret_cast<FlashSpriteDef*>(flp->p6.get() + u32(clip) * 0x18);
    };
    for (const char* r : kPcRows)
        if ((std::strcmp(r, "PCControls") == 0) == (track_named(flp, list_def(), r) != nullptr)) return false;
    // the template: Controller Display's clip, one depth showing one text
    const FlashTrack* tt = track_named(flp, list_def(), "Controller");
    const u16 tchr = named_chr(flp, tt, "Controller");
    if (chr_kind(flp, tchr) != 7 || chr_index(flp, tchr) >= u32(flp->n6)) return false;
    const auto* tdef = reinterpret_cast<const FlashSpriteDef*>(flp->p6.get() + chr_index(flp, tchr) * 0x18);
    if (u32(tdef->depths) != 1 || !u32(tdef->tracks.get()->count)) return false;
    const FlashTrack& ttext = *tdef->tracks.get();
    const u16 text_chr = ttext.places.get()[0].chr;
    if (chr_kind(flp, text_chr) != 4 || chr_index(flp, text_chr) >= u32(flp->n3)) return false;
    for (u32 i = 0; i < u32(ttext.count); ++i)
        if (u32(ttext.places.get()[i].chr) != text_chr) return false;
    // the handlers
    u8* up = labelled_block(flp, L.up_label);
    u8* down = labelled_block(flp, L.down_label);
    u8* cross = cross_block(flp, L.cross_flags, L.var);
    const u32 at_up = chain_start(up, L.var), at_down = chain_start(down, L.var), at_cross = chain_start(cross, L.var);
    if (!at_up || !at_down || !at_cross) return false;
    // the matrices to add: every placement of the rows, the new one's (a copy of Controller Display's) counted twice
    u32 moved = 0;
    for (const char* r : kPcRows) {
        const char* name = std::strcmp(r, "PCControls") == 0 ? "Controller" : r;
        for (u32 d = 0; d < u32(list_def()->depths); ++d) {
            const FlashTrack& t = list_def()->tracks.get()[d];
            for (u32 i = 0; i < u32(t.count); ++i) moved += place_named(flp, t.places.get()[i], name);
        }
    }
    if (u32(u16(flp->n8)) + moved > 0xffff || u32(u16(flp->n10)) + 16 > 0xffff) return false;

    // ---- the row
    // its text: a copy of Controller Display's record, bound to "Controls" below
    const u32 text_idx = flp->n3;
    std::memcpy(pc_grow(flp->p3, text_idx, 0x24, 1), flp->p3.get() + chr_index(flp, text_chr) * 0x24, 0x24);
    flp->n3 = text_idx + 1;
    // its characters: the text and the clip
    const u32 clip_idx = flp->n6;
    const u16 new_text_chr = u16(u32(flp->n0)), new_clip_chr = u16(u32(flp->n0) + 1);
    u8* ch = pc_grow(flp->p0, flp->n0, 4, 2);
    wu16(ch, 4);
    wu16(ch + 2, u16(text_idx));
    wu16(ch + 4, 7);
    wu16(ch + 6, u16(clip_idx));
    flp->n0 = u32(flp->n0) + 2;
    // its clip: Controller Display's, its one track showing the new text (tdef stays readable: pc_grow keeps the old)
    auto* nd = reinterpret_cast<FlashSpriteDef*>(pc_grow(flp->p6, clip_idx, 0x18, 1));
    flp->n6 = clip_idx + 1;
    std::memcpy(nd, tdef, 0x18);
    auto* ntrack = reinterpret_cast<FlashTrack*>(pc_alloc(sizeof(FlashTrack)));
    *ntrack = ttext;
    auto* nplaces = reinterpret_cast<FlashPlace*>(pc_alloc(u32(ttext.count) * sizeof(FlashPlace)));
    for (u32 i = 0; i < u32(ttext.count); ++i) {
        nplaces[i] = ttext.places.get()[i];
        nplaces[i].chr = new_text_chr;
    }
    ntrack->places = nplaces;
    nd->tracks = ntrack;
    // its placements in the list: Controller Display's (the run named "Controller" and the removal after it)
    const u16 name_off = u16(flp->n10);
    {
        static const char kName[] = "PCControls";
        u8* s = pc_grow(flp->p10, u16(flp->n10), 1, sizeof kName);
        std::memcpy(s, kName, sizeof kName);
        flp->n10 = u16(u32(u16(flp->n10)) + sizeof kName);
    }
    FlashSpriteDef* def = list_def();   // (p6 was copied: the list's clip is the new copy's)
    const FlashTrack* ct = track_named(flp, def, "Controller");
    auto* rplaces = reinterpret_cast<FlashPlace*>(pc_alloc((u32(ct->count) + 1) * sizeof(FlashPlace)));
    u32 rn = 0;
    bool in_run = false;
    for (u32 i = 0; i < u32(ct->count); ++i) {
        const FlashPlace& p = ct->places.get()[i];
        if (place_named(flp, p, "Controller")) {
            rplaces[rn] = p;
            rplaces[rn].chr = new_clip_chr;
            rplaces[rn].name = name_off;
            ++rn;
            in_run = true;
        } else if (in_run) {
            rplaces[rn++] = FlashPlace{p.frame, 0, 0, 0, 0xffff};
            in_run = false;
        }
    }
    auto* tracks = reinterpret_cast<FlashTrack*>(pc_alloc((u32(def->depths) + 1) * sizeof(FlashTrack)));
    std::memcpy(tracks, def->tracks.get(), u32(def->depths) * sizeof(FlashTrack));
    FlashTrack& nt = tracks[u32(def->depths)];
    nt.depth = ct->depth;   // drawn at Controller Display's depth (the rows do not overlap)
    nt.count = u16(rn);
    nt.places = rplaces;
    def->tracks = tracks;
    def->depths = u16(u32(def->depths) + 1);

    // ---- the ten rows spread evenly: each placement a new matrix, moved by its row's step
    u8* mx = pc_grow(flp->p8, u16(flp->n8), 0x14, moved);
    u16 next = u16(flp->n8);
    flp->n8 = u16(u32(u16(flp->n8)) + moved);
    for (u32 r = 0; r < 10; ++r) {
        s32 base = 0;
        bool have_base = false;
        for (u32 d = 0; d < u32(def->depths); ++d) {
            const FlashTrack& t = def->tracks.get()[d];
            auto* pl = const_cast<FlashPlace*>(t.places.get());
            for (u32 i = 0; i < u32(t.count); ++i) {
                if (!place_named(flp, pl[i], kPcRows[r])) continue;
                if (!have_base) base = place_y(flp, pl[i]), have_base = true;
                const s32 dy = s32(L.first_y) + s32(r) * s32(L.step) - base;
                if (u32(pl[i].matrix)) {
                    std::memcpy(mx, flp->p8.get() + u32(pl[i].matrix) * 0x14, 0x14);
                } else {   // (the parent's: identity)
                    std::memset(mx, 0, 0x14);
                    *reinterpret_cast<be<u32>*>(mx) = 0x10000u;
                    *reinterpret_cast<be<u32>*>(mx + 0xc) = 0x10000u;
                }
                wu16(mx + 0x12, u16(s16(s32(s16(ru16(mx + 0x12))) + dy)));
                pl[i].matrix = next++;
                mx += 0x14;
            }
        }
    }

    // ---- its text
    bind->index = u16(text_idx);
    flp_bind_centre(bind, flp);

    // ---- its actions
    auto row = [&](const char* name) { return std::string(L.rows) + name; };
    auto hint = [&](const char* name) { return std::string(L.hints) + name; };
    u32 ends[3];
    {   // up: Vibration -> Controls -> Controller Display
        SwfAsm a;
        u32 s = a.if_is(L.var, "8");
        a.show(row("Vibration"), "Off");
        a.show(row("PCControls"), "On");
        a.show(hint("ButtonSelectBack"), "On");
        a.show(hint("ButtonBack"), "Off");
        a.set(L.var, "11");
        ends[0] = a.branch(0x99);
        a.land(s, a.n);
        s = a.if_is(L.var, "11");
        a.show(row("PCControls"), "Off");
        a.show(row("Controller"), "On");
        a.set(L.var, "7");
        ends[1] = a.branch(0x99);
        a.land(s, a.n);
        splice_blocks(up, at_up, a, ends, 2);
    }
    {   // down: Controller Display -> Controls -> Vibration
        SwfAsm a;
        u32 s = a.if_is(L.var, "7");
        const u32 c = L.config_var ? a.if_is(L.config_var, "0") : 0;
        a.show(row("Controller"), "Off");
        a.show(row("PCControls"), "On");
        a.set(L.var, "11");
        if (L.config_var) a.land(c, a.n);
        ends[0] = a.branch(0x99);
        a.land(s, a.n);
        s = a.if_is(L.var, "11");
        a.show(row("PCControls"), "Off");
        a.show(row("Vibration"), "On");
        a.show(hint("ButtonBack"), "On");
        a.show(hint("ButtonSelectBack"), "Off");
        a.set(L.var, "8");
        ends[1] = a.branch(0x99);
        a.land(s, a.n);
        splice_blocks(down, at_down, a, ends, 2);
    }
    {   // cross on Controls: the select sound, the controls screen
        SwfAsm a;
        const u32 s = a.if_is(L.var, "11");
        a.set("PS2_Sound1", "SND_MM_SELECT");
        a.set("PS2_PC_Controls", "1");
        ends[0] = a.branch(0x99);
        a.land(s, a.n);
        splice_blocks(cross, at_cross, a, ends, 1);
    }
    return true;
}

void resolve_name_list(u8* list, u8* strings) {
    const u16 n = ru16(list + 2);
    if (!n) return;
    u8* elems = rp(list + 4);
    for (u16 i = 0; i < n; ++i) {
        u8* e = elems + u32(i) * 8;
        const u32 w = ru32(e + 4);
        if (w == 0xffff) {
            wp(e + 4, nullptr);
            continue;
        }
        const u32 sum = w + addr_of(strings);
        if (!sum) {
            wp(e + 4, nullptr);
            continue;
        }
        wp(e + 4, static_cast<u8*>(find_named(ptr<char>(sum))));
    }
}

}  // namespace

// @gow1 00182530 @gow1 00182d2c
ObjHdr* flp_record_load(ObjClass*, RecordHeader* rec, u8* payload) {
    u8* data = payload;
    if (!(u16(rec->flags) & kRecordOwnBuffer)) {
        data = static_cast<u8*>(mem::heap_alloc(mem::heap_current(), rec->size, 0x10));
        std::memcpy(data, payload, rec->size);   // @lib gow1 0031c028 memcpy
    } else {
        rec->flags = u16(u16(rec->flags) | 0x5000);
    }
    FlpIo io;
    io.file = nullptr;
    io.cursor = data;
    io.base = data;
    io.load = 1;
    FlpMovie* flp = nullptr;
    flp_parse(&io, &flp);
    const bool hud = std::strcmp(rec->name, "FLP_HUD") == 0;
    const bool shell = std::strcmp(rec->name, "FLP_Shell") == 0;
    const bool pc_shell = shell && patch_pc_shell(flp);   // PC: all nine Options rows (above)
    const bool pc_hud = hud && patch_pc_hud(flp);
    if (hud && !pc_hud) patch_hud(flp);
    else if (shell && !pc_shell) patch_shell(flp);
    if (shell) {
        *reinterpret_cast<bep<FlpMovie>*>(g_0069e7e8 + 0x34) = flp;
        for (FlpBind& b : g_shell_binds) flp_bind(&b, flp);
        g_res_shell.movie = 0;
        if (pc_shell) {
            for (u32 i = 0; i < 4; ++i) flp_bind_right(&g_shell_pc_binds[i], flp);
            res_bind(g_res_shell, flp, true);   // (issue #85) the Resolution values
        }
    } else if (hud) {
        *reinterpret_cast<bep<FlpMovie>*>(g_0069e7e8 + 0x38) = flp;
        for (FlpBind& b : g_hud_binds) flp_bind(&b, flp);
        g_res_hud.movie = 0;
        if (pc_hud) {
            for (u32 i = 0; i < 4; ++i) flp_bind_right(&g_hud_pc_binds[i], flp);
            res_bind(g_res_hud, flp, true);
        }
    }
    // PC: the Options lists' "Controls" row (above; with the PC rows only)
    if (pc_shell) add_controls_row(flp, kShellControls, &g_shell_controls_bind);
    if (pc_hud) add_controls_row(flp, kHudControls, &g_hud_controls_bind);
    if (u32(flp->n1)) {
        for (u32 i = 0; i < u32(flp->n1); ++i) resolve_name_list(flp->p1.get() + i * 8, flp->p10.get());
    }
    if (u32(flp->n2)) {
        for (u32 i = 0; i < u32(flp->n2); ++i) {
            u8* e = flp->p2.get() + i * 0x24;
            if (rp(e + 0x14) && ru32(e)) {
                for (u32 j = 0; j < ru32(e); ++j) resolve_name_list(rp(e + 0x14) + j * 8, flp->p10.get());
            }
        }
    }
    return reinterpret_cast<ObjHdr*>(flp);
}

}  // namespace gowc::engine
