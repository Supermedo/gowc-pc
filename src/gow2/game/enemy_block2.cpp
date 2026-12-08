// SuperMedo God of War Collection PC - decompiled GOW2: an enemy AI blocking a hit. GOW1's
// enemy_ai_block (src/gow1/foe/enemy_attack.cpp) read a "Block Modifier Tweaks" entry; GOW2 keeps three lists in the
// AI's tweaks (+0x38): +0x20 by the hit's data (12 bytes: +0 the chance, +4 the data's +0xc, +8 / +9 the least and
// the most recent hits), +0x24 by the move number (8 bytes: +0 the chance, +4 the move, +5 / +6 least and most) and
// +0x28 by the hit's kind bits (8 bytes: +0 the chance, +4 the bits). A block picks an action from the decision
// tree's leaf's second list (+8) and puts its move set on the creature's hit volumes. The hero's recent hits are
// counted in the stats (0x57796c): eight moves (+0 timers, +0x20 counts, +0x30 moves) and twelve hit datas (+0x70
// counts, +0x88 the datas).
#include <cmath>
#include <cstring>

#include "gowc/types.h"
#include "gow1/engine/util_rng.h"

extern "C" {
extern gowc::u8 g_0057796c[0xb8];       // the hero's hit stats (game_flow2.cpp)
extern gowc::u8 g_0056bc90[0x30];       // the player vars (+0x28 the far distance)
extern gowc::be<gowc::u32> g_00577518;  // the object handle table
extern gowc::be<gowc::u32> g_00576790;  // GBL_Global
extern gowc::be<gowc::u16> g_005434a0;  // the difficulty
extern gowc::be<gowc::u32> g_00577968;  // the player
extern gowc::be<gowc::u32> g_00576730;  // a tweak block (+4: the hero level row)
extern gowc::be<gowc::u32> g_00577658;  // the hero state flags (0x200: the god blades)
extern gowc::u8 g_005775b8[0x3b4];      // the hero state (+0x8a its magic)
}

namespace gowc::game {
u8* ai_pick2(u8* blk, u8* c, u8* obj);                               // 0x12bb4 (ai_decide2.cpp)
s32 ai_tests_hold2(u8* blk, u8* act, u8* c, u8* obj);                // 0x129e4 (ai_decide2.cpp)
void hit_volumes_set2(f32 t, void* hv, u8* set, u32 now);            // 0xec2e0 (reactive2.cpp)
}  // namespace gowc::game

namespace gowc::game {
namespace {
template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }
be<u32>& w(void* base, u32 off) { return at<be<u32>>(base, off); }
be<f32>& f(void* base, u32 off) { return at<be<f32>>(base, off); }
be<u16>& h16(void* base, u32 off) { return at<be<u16>>(base, off); }
u8* p8(u32 a) { return ptr<u8>(a); }
// a self-relative word (0: none)
u8* rel(u8* p) {
    const u32 o = w(p, 0);
    return o ? ptr<u8>(addr_of(p) + o) : nullptr;
}
// a self-relative list: the count in the low 12 bits, the offset in the top 20
u8* rel12(u8* p) {
    const s32 v = s32(u32(w(p, 0)));
    return v ? ptr<u8>(addr_of(p) + u32(v >> 12)) : nullptr;
}
s32 count12(u8* p) { return s32(u32(w(p, 0)) & 0xfff); }
}  // namespace

// @gow2 0008a18c  (GOW1 player_context_hits 0x71d18) the hero's recent hits with `move` (0: none)
u32 hit_stats_move_count2(u8* s, s16 move) {
    for (u32 i = 0; i < 8; ++i)
        if (s16(u16(h16(s, 0x30 + 2 * i))) == move) return h16(s, 0x20 + 2 * i);
    return 0;
}

// @gow2 0008a144  the hero's recent hits with the hit data `data` (0: none)
u32 hit_stats_data_count2(u8* s, u32 data) {
    for (u32 i = 0; i < 12; ++i)
        if (u32(w(s, 0x88 + 4 * i)) == data) return h16(s, 0x70 + 2 * i);
    return 0;
}

// @gow2 0008a05c  (GOW1 player_context_hit 0x71c10) a hit with `move` counted: its slot, else the one with the
// smallest timer below the far distance (each slot that is the smallest so far gets its count cleared on the way),
// gets the move, a timer of 20 and one more count. (No slot below: index -1, as the PS3.)
void hit_stats_count_move2(u8* s, s16 move) {
    f32 least = *reinterpret_cast<const be<f32>*>(g_0056bc90 + 0x28);
    s32 slot = -1;
    for (s32 i = 0; i < 8; ++i) {
        if (s16(u16(h16(s, 0x30 + 2 * u32(i)))) == move) {
            slot = i;
            break;
        }
        const f32 t = f(s, 4 * u32(i));
        if (t < least) {
            least = t;
            slot = i;
            h16(s, 0x20 + 2 * u32(i)) = 0;
        }
    }
    const u32 cnt = u16(h16(s, u32(0x20 + 2 * slot)));
    f(s, u32(4 * slot)) = 20.0f;
    h16(s, u32(0x30 + 2 * slot)) = u16(move);
    h16(s, u32(0x20 + 2 * slot)) = u16(cnt + 1);
}

// @gow2 00012fa0  an action of the leaf's second list (+8) at random, by weight (+4), among those whose tests
// hold (the generator steps once even with none)
u8* ai_choose_block2(u8* blk, u8* leaf, u8* c, u8* obj) {
    if (!leaf) return nullptr;
    const s32 n = count12(leaf + 8);
    if (n <= 0) {
        engine::rng_next(&engine::g_rng);
        return nullptr;
    }
    u8* list = rel12(leaf + 8);
    u8* cand[0x40];
    s32 count = 0;
    f32 total = 0.0f;
    for (s32 i = 0; i < n; ++i) {
        u8* e = rel(list + u32(i) * 4);
        if (!ai_tests_hold2(blk, e, c, obj)) continue;
        total = total + f32(f(e, 4));
        if (count < 0x40) cand[count++] = e;
    }
    f32 r = engine::rng_next(&engine::g_rng);
    if (count <= 0) return nullptr;
    r = r * total;
    if (r <= f32(f(cand[0], 4))) return cand[0];
    for (s32 k = 1; k < count; ++k) {
        r = r - f32(f(cand[k - 1], 4));
        if (f32(f(cand[k], 4)) >= r) return cand[k];
    }
    return nullptr;
}

// @gow2 00045e44  a block tried with `chance` (0..1): the tree's leaf against `obj` (kept at +0x18), luck, then its
// block action's move set (+0xc) on the creature's hit volumes. 1: blocked
s32 enemy_ai_block_try2(f32 chance, u8* a, u8* obj) {
    u8* blk = a + 0x10;
    u8* leaf = ai_pick2(blk, p8(w(a, 4)), obj);
    w(blk, 8) = addr_of(leaf);
    if (!leaf) return 0;
    if (!(engine::rng_next(&engine::g_rng) <= chance)) return 0;
    u8* act = ai_choose_block2(blk, p8(w(blk, 8)), p8(w(a, 4)), obj);
    if (!act) return 0;
    hit_volumes_set2(-1.0f, p8(w(p8(w(a, 4)), 0x1c0)), rel(act + 0xc), 1);
    return 1;
}

namespace {
// the chance from `mb` (the count at the least `mn`) to 1 (at the most `lim`)
f32 ramp(f32 mb, s32 cnt, s32 mn, s32 lim) {
    return std::fmaf(1.0f - mb, f32(cnt - mn) / f32(lim - mn), mb);
}
}  // namespace

// @gow2 00045f60  by the hit's kind bits: the first entry (+0x28) sharing a bit with `mask` decides with its chance
s32 enemy_ai_block_by_mask2(u8* a, u8* obj, u32 mask) {
    u8* tw = p8(w(a, 0x38));
    const s32 n = count12(tw + 0x28);
    u8* list = rel12(tw + 0x28);
    for (s32 i = 0; i < n; ++i) {
        u8* e = list + u32(i) * 8;
        if (mask & u32(w(e, 4))) return enemy_ai_block_try2(f(e, 0), a, obj) != 0 ? 1 : 0;
    }
    return 0;
}

// @gow2 0004602c  by the move number: with an entry (+0x24) for it, once the hero's recent hits with it reach the
// most a sure block is tried, from the least on one with the ramped chance; a move that is not blocked is counted
s32 enemy_ai_block_by_move2(u8* a, u8* obj, s32 move) {
    u8* tw = p8(w(a, 0x38));
    const s32 n = count12(tw + 0x24);
    u8* list = rel12(tw + 0x24);
    for (s32 i = 0; i < n; ++i) {
        u8* e = list + u32(i) * 8;
        if (s32(s8(e[4])) != move) continue;
        const s32 lim = s8(e[6]);
        const s32 cnt = s32(u16(hit_stats_move_count2(g_0057796c, s16(move))));
        if (!(lim > cnt) && enemy_ai_block_try2(1.0f, a, obj)) return 1;
        const s32 mn = s8(e[5]);
        if (!(mn > cnt) && enemy_ai_block_try2(ramp(f(e, 0), cnt, mn, lim), a, obj)) return 1;
        break;
    }
    hit_stats_count_move2(g_0057796c, s16(move));
    return 0;
}

// @gow2 000461ec  by the hit's data (its +0xc against the entries' +4, +0x20): the counts of that data as for moves
// (nothing counted)
s32 enemy_ai_block_by_data2(u8* a, u8* obj, u32 data) {
    u8* tw = p8(w(a, 0x38));
    const u32 id = w(p8(data), 0xc);
    const s32 n = count12(tw + 0x20);
    u8* list = rel12(tw + 0x20);
    for (s32 i = 0; i < n; ++i) {
        u8* e = list + u32(i) * 12;
        if (u32(w(e, 4)) != id) continue;
        const s32 lim = s8(e[9]);
        const s32 cnt = s32(u16(hit_stats_data_count2(g_0057796c, data)));
        if (!(lim > cnt) && enemy_ai_block_try2(1.0f, a, obj)) return 1;
        const s32 mn = s8(e[8]);
        if (mn > cnt) return 0;
        return enemy_ai_block_try2(ramp(f(e, 0), cnt, mn, lim), a, obj) != 0 ? 1 : 0;
    }
    return 0;
}

// @gow2 00063bd4  a damage scaled by GBL_Global's rows: the difficulty's (+0xc4, 0x38 bytes: +4); with a player the
// hero level's (+0xc0, 0x24 bytes, the row at 0x576730 +4: +4) and with the god blades on (0x200) its magic's (+0xbc,
// 0x50 bytes, the hero state's +0x8a: +0x34)
f32 damage_scale2(f32 v) {
    u8* gbl = p8(u32(g_00576790));
    v = v * f32(f(rel12(gbl + 0xc4) + s32(s16(u16(g_005434a0))) * 0x38, 4));
    if (!u32(g_00577968)) return v;
    v = v * f32(f(rel12(gbl + 0xc0) + u32(w(p8(u32(g_00576730)), 4)) * 0x24, 4));
    if (!(u32(g_00577658) & 0x200)) return v;
    return v * f32(f(rel12(gbl + 0xbc) + u32(g_005775b8[0x8a]) * 0x50, 0x34));
}

// @gow2 000467a4  the AI's slot 2: its hits' damage rate (its second tweaks +0x3c, the record +8 (self-relative):
// +8) scaled (0x63bd4)
f32 enemy_ai_damage_rate2(u8* a, s32) { return damage_scale2(f(rel(p8(w(a, 0x3c)) + 8), 8)); }

// @gow2 0004773c  (GOW1 enemy_ai_block 0x3bf1c) the AI's slot 4: a hit from `attacker` (an instance; its first
// object handle names the object) with the hit data `data`, the move number `move` (-1: none) and the kind bits
// `mask`: against a blockable object (+0x16c 0x200000) by the data, then the move; then by the kind bits. 1: it
// blocks
s32 enemy_ai_block2(u8* a, u32 attacker, u32 data, s32 move, u32 mask) {
    u8* in = p8(attacker);
    u32 h = 0;
    if (u8* head = p8(w(in, 0xf4))) {
        for (u8* n = p8(w(head, 0)); n != head; n = p8(w(n, 0))) {
            if (!(u32(w(n, 8)) & 0xe0000000u)) {
                h = w(n, 8);
                break;
            }
        }
    }
    if (h & 0xe0000000u) return 0;
    u8* e = p8(u32(g_00577518) + 8 + (h & 0x1ff) * 12);
    if (u32(w(e, 0)) != h) return 0;
    u8* obj = p8(w(e, 8));
    if (!obj) return 0;
    if (u32(w(obj, 0x16c)) & 0x200000u) {
        if (data && enemy_ai_block_by_data2(a, obj, data)) return 1;
        if (move != -1 && enemy_ai_block_by_move2(a, obj, move)) return 1;
    }
    if (!mask) return 0;
    return enemy_ai_block_by_mask2(a, obj, mask) != 0 ? 1 : 0;
}

u8 hero_item_byte2(u32 item);   // 0x89a50 (hero_stats2.cpp)

// @gow2 0008de28  the player's slot 2: Kratos's hits' damage rate: the difficulty row's +0 x the hero level row's +0;
// unless `plain`, x the weapon's: the god blades (0x200) its magic row's +0x30; else (0x800) item 0xf's row (GBL
// +0xe4, 0x14 bytes), (0x400) item 0xe's (+0xe0, 0x38), (0x1000) item 0x11's (+0xec, 0x28), each its +0; else the
// blades' level row (+0xb8, 0x20 bytes, by the hero state's +0x89) +0x10
f32 player_damage_rate2(u8*, u32 plain) {
    u8* gbl = p8(u32(g_00576790));
    f32 v = f32(f(rel12(gbl + 0xc4) + s32(s16(u16(g_005434a0))) * 0x38, 0)) *
            f32(f(rel12(gbl + 0xc0) + u32(w(p8(u32(g_00576730)), 4)) * 0x24, 0));
    if (plain) return v;
    const u32 fl = g_00577658;
    if (fl & 0x200) return v * f32(f(rel12(gbl + 0xbc) + u32(g_005775b8[0x8a]) * 0x50, 0x30));
    if (fl & 0x800) return v * f32(f(rel12(gbl + 0xe4) + u32(hero_item_byte2(0xf)) * 0x14, 0));
    if (fl & 0x400) return v * f32(f(rel12(gbl + 0xe0) + u32(hero_item_byte2(0xe)) * 0x38, 0));
    if (fl & 0x1000) return v * f32(f(rel12(gbl + 0xec) + u32(hero_item_byte2(0x11)) * 0x28, 0));
    return v * f32(f(rel12(gbl + 0xb8) + u32(g_005775b8[0x89]) * 0x20, 0x10));
}

}  // namespace gowc::game
