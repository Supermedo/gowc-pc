// SuperMedo God of War Collection PC - decompiled GOW2: the HUD fed from the hero a frame (player_frame2's step
// 0x908cc, GOW1 player_hud 0x76928 reworked), the HUD taken down (GOW1 game_hud_off), the selected magic's cost
// test (GOW1 magic_ready / magic_affordable) and the rage meter's progress. GOW2's game object keeps its HUD
// variables at other offsets than GOW1's (0x14.. values, 0x308.. events, 0x1fe4.. shown copies), and the hero's
// values live in the hero state (0x5775b8), so this is not shared with GOW1.
#include <climits>
#include <cmath>

#include "gow1/engine/object.h"

extern "C" {
extern gowc::u8 g_005775b8[0x3b4];          // the hero state (hero_stats2.cpp)
extern gowc::u8 g_00577a24[0x98];           // the hero state's +0x46c.. (separate storage, player_steps2.cpp)
extern gowc::be<gowc::u32> g_005761f4;      // the game object (game_init.cpp)
extern gowc::be<gowc::u32> g_00576790;      // the "GBL_Global" block
extern gowc::be<gowc::u32> g_00576758;      // set: no control turn on a camera change (follow_cam2.cpp)
extern gowc::be<gowc::u32> g_00576770;      // set: magic costs nothing (unless the creature's 0x4000)
extern gowc::be<gowc::u16> g_005434a0;      // the difficulty (an index into its rows)
extern gowc::be<gowc::s32> g_0058d770;      // the magic 2 count (compared with its item row's +0 byte)
extern gowc::be<gowc::f32> g_0056baec;      // the frame's step in seconds
extern gowc::be<gowc::f32> g_0056baf0;      // the frame step (60ths)
extern gowc::be<gowc::f32> g_0056bafc[];    // the time-scale groups' rates
extern gowc::u8 g_00577c30[0x278];           // the game flow's block (+0x70.. the HUD slots, 4 bytes each)
}
namespace gowc::platform { void trophy_unlock(s32 id); }   // 0x148340

namespace gowc::game {
void game_prompts_redraw2(u32 g);                                          // 0x31bc0 (game_object2.cpp)
void game_hit_counter2(u8* g, u32 mode, s32 value, s32 amount, s32 msg);   // 0x31c20 (game_object2.cpp)
void game_set_prompt2(void* gv, u32 hash);                                 // 0x2fdd4 (game_object2.cpp)
void hero_hud_sync2(u8* p);                                                // 0x89168 (hero_stats2.cpp)
s32 hero_all_upgraded2(u32 p);                                             // 0x89d8c (hero_stats2.cpp)
u8 hero_item_byte2(u32 item);                                              // 0x89a50 (hero_stats2.cpp)
u8* screen_obj2();                                                         // 0x11f528 (camera_object2.cpp)

namespace {
template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }
be<u32>& w(void* base, u32 off) { return at<be<u32>>(base, off); }
be<f32>& f(void* base, u32 off) { return at<be<f32>>(base, off); }
u8* p8(u32 a) { return ptr<u8>(a); }

u8* H() { return g_005775b8; }
// the hero state's +0x4b4..+0x4d7 (the shown values, the rage icon) lie in 0x577a24 on the PS3, a separate array
// here: reached from it (fix: H() + 0x4b4 ran past the 0x3b4 array onto the auto-aim data at 0x577a24 +0x34..)
u8* HX() { return g_00577a24 - 0x46c; }
u8* gbl() { return p8(u32(g_00576790)); }
u8* game() { return p8(u32(g_005761f4)); }
void redraw(u8* g) { game_prompts_redraw2(addr_of(g)); }

// a self-relative (>> 12) pointer word at a (0: none)
u32 rel12(u32 a) {
    const u32 off = *ptr<be<u32>>(a);
    return off ? u32(s32(off) >> 12) + a : 0u;
}

// fctiwz: truncation toward 0, saturating (NaN gives the minimum)
s32 trunc_s32(f32 v) {
    if (v != v) return INT32_MIN;
    if (v >= 2147483648.0f) return INT32_MAX;
    if (v < -2147483648.0f) return INT32_MIN;
    return s32(v);
}

// a game variable set to v (its event +ev to e) and the prompts redrawn when it changed
void set_value(u32 off, s32 v, u32 ev) {
    u8* g = game();
    if (s32(w(g, off)) == v) return;
    w(g, off) = u32(v);
    w(g, ev) = 2u;
    redraw(g);
}

// the meter bar (+0x1ff0, its event +0x308) taken down
void meter_bar_hide(u8* g) {
    w(g, 0x308) = 0u;
    w(g, 0x1ff0) = 0u;
    redraw(g);
    w(g, 0x1ff8) = 0u;
    w(g, 0x1ff4) = 0u;
}
}  // namespace

// @gow2 000b3e38  (GOW1 prompt_set 0xa4240's store) HUD slot `slot`'s word (the flow block +0x7c + 4 slot) set to v
void hud_slot_set2(u32 slot, s32 v) { w(g_00577c30, 0x7c + 4 * slot) = u32(v); }

// @gow2 0008a308  the hero state's +0xa0 bit 0x20 (the HUD's values changed this frame)
s32 hero_hud_changed2(u8*) { return s32(u32(w(H(), 0xa0)) & 0x20u); }

// @gow2 0008a270  (GOW1 magic_affordable) `cost` (times the difficulty row's +8; GBL +0xc4 rows of 0x38) is no
// more than the magic (hero state +0x60); else 1 only with free magic (0x576770) and the creature's +0x168 bit
// 0x4000 clear
s32 magic_affordable2(u8* p, f32 cost) {
    const u32 row = rel12(addr_of(gbl()) + 0xc4) + u32(s32(s16(u16(g_005434a0))) * 0x38);
    if (cost * f32(*ptr<be<f32>>(row + 8)) <= f32(f(H(), 0x60))) return 1;
    if (u32(g_00576770) == 0) return 0;
    return ((u32(w(p8(u32(w(p, 4))), 0x168)) >> 14) & 1) ^ 1;
}

// @gow2 000904ec  (GOW1 magic_ready 0x71e98) the selected magic (hero state +0x93) can be cast: *ready 1 when so.
// Magic 3 in the creature's state 0x4000 with the screen object's +0x68c bit 0x400 gives its cost test as is; else
// the creature must stand, walk or be in the air (+0x168 & 0x104f). Magic 1, 2, 3, 6 and 16 test their item
// level's cost (GBL +0x110 rows of 0x60 +0xc; +0xf4 rows of 0x5c +4, and its +0 count above 0x58d770; +0x114 rows
// of 0xb8 or GBL +0x118 in state 0x4000; +0xf0 rows of 0x68; 0.01); the others are always ready
s32 magic_ready2(u8* p, be<u32>* ready) {
    *ready = 0u;
    const u32 m = H()[0x93];
    auto in_4000 = [] { return (u32(w(p8(u32(w(p8(u32(w(H(), 0x3b0))), 4))), 0x168)) & 0x4000u) != 0; };
    auto cost3 = [&]() -> f32 {
        if (in_4000()) return f(gbl(), 0x118);
        return *ptr<be<f32>>(rel12(addr_of(gbl()) + 0x114) + u32(hero_item_byte2(3)) * 0xb8);
    };
    auto yes = [&] {
        *ready = 1u;
        return 1;
    };
    if ((u32(w(p8(u32(w(p, 4))), 0x168)) & 0x4000u) && m == 3 && (u32(w(screen_obj2(), 0x68c)) & 0x400u)) {
        const s32 r = magic_affordable2(p, cost3());
        *ready = u32(r);
        return r;
    }
    const u32 st = w(p8(u32(w(p, 4))), 0x168);
    if (!(st & 1) && !(st & 2) && !(st & 0x104c)) return 0;
    switch (m) {
    case 1: {
        const u32 i = hero_item_byte2(1);
        return magic_affordable2(p, *ptr<be<f32>>(rel12(addr_of(gbl()) + 0x110) + i * 0x60 + 0xc)) ? yes() : 0;
    }
    case 2: {
        const u32 i = hero_item_byte2(2);
        const u32 e = rel12(addr_of(gbl()) + 0xf4) + i * 0x5c;
        if (!magic_affordable2(p, *ptr<be<f32>>(e + 4))) return 0;
        return s32(s8(*ptr<u8>(e))) > s32(g_0058d770) ? yes() : 0;
    }
    case 3:
        return magic_affordable2(p, cost3()) ? yes() : 0;
    case 6: {
        const u32 i = hero_item_byte2(6);
        return magic_affordable2(p, *ptr<be<f32>>(rel12(addr_of(gbl()) + 0xf0) + i * 0x68)) ? yes() : 0;
    }
    case 16:
        return magic_affordable2(p, 0.01f) ? yes() : 0;   // TOC 0x53a8c8
    default:
        return yes();
    }
}

// @gow2 0010dca0  the level reached in a progress table (+0x3c: count in the low 12 bits, self-relative entries of
// 0x24 bytes, an s16 threshold at +0): the last entry whose threshold is not above v (-1: none). *pct (if given)
// the percent of the way to the next one (0 past the last or before the first)
s32 table_level2(u8* t, s32 v, be<s32>* pct) {
    const s32 n = s32(u32(w(t, 0x3c)) & 0xfff);
    const u32 base = rel12(addr_of(t) + 0x3c);
    auto thr = [base](s32 i) { return s32(s16(*ptr<be<u16>>(base + u32(i) * 0x24))); };
    for (s32 i = 0; i < n; ++i) {
        if (thr(i) <= v) continue;
        if (!pct) return i - 1;
        *pct = 0;
        if (i <= 0) return i - 1;
        *pct = (v - thr(i - 1)) * 100 / (thr(i) - thr(i - 1));
        return i - 1;
    }
    if (pct) *pct = 0;
    return n - 1;
}

// @gow2 0003c3b8  (GOW1 game_hud_off 0x2dce0) the HUD taken down; `all` also takes down the meter bar (unless held,
// +0x1ff8), the rage meter (+0x424 / +0x38), the hit counter and the timer (+0x2014, +0x44 / +0x48); the prompt
// cleared and the six enemy meters (+0x20.., shown +0x1ffc.., events +0x32c..) hidden with their values kept
void game_hud_off2(u8* g, u32 all) {
    if (all) {
        if (u32(w(g, 0x1ff8)) == 0 && u32(w(g, 0x1ff0)) != 0) meter_bar_hide(g);
        if (u32(w(g, 0x424)) != 0) {
            const u32 v = w(g, 0x38);
            w(g, 0x424) = 0u;
            w(g, 0x348) = 0u;
            w(g, 0x38) = v;
            redraw(g);
        }
        game_hit_counter2(g, 0, 0, 0, 0);
        if (u32(w(g, 0x2014)) != 0 || u32(w(g, 0x44)) != 0 || u32(w(g, 0x48)) != 0) {
            w(g, 0x2014) = 0u;
            w(g, 0x358) = 0u;
            w(g, 0x44) = 0u;
            w(g, 0x48) = 0u;
            redraw(g);
        }
    }
    game_set_prompt2(g, 0);
    w(g, 0x344) = 0u;
    redraw(g);
    for (u32 i = 0; i < 6; ++i) {
        const u32 v = w(g, 0x20 + 4 * i);
        if (u32(w(g, 0x1ffc + 4 * i)) != 0) {
            w(g, 0x32c + 4 * i) = 0u;
            w(g, 0x1ffc + 4 * i) = 0u;
            redraw(g);
        }
        w(g, 0x20 + 4 * i) = v;
    }
}

// @gow2 000908cc  (GOW1 player_hud 0x76928) the HUD fed from the hero (only with no interface event pending, +0x304
// -1, and the game's interface, +0x1fe8 2): with the control turn held, hero state bit 8 or no health the HUD comes
// down. Health (creature +0x170), its top (+0x174), magic (+0x60) and its top (GBL +4 by +0x87), the third bar
// (+0x64) and its cap (GBL +8 by +0x88), the orbs (+0x70) and the magic (+0x93) are kept at hero state +0x4b4..;
// a change (or a hit volume move without flag 8 / the magic charging +0x6c / bit 0x20) brings the meter bar up for
// GBL +0x20 seconds (player +0x180). Then the values (+0x14 / +0x18 / +0x1c / +0x234), the charging light, the
// rage meter (GBL +0xbc rows of 0x50 by +0x8a: the level of the player's +0x28 and its percent, the rage +0x68 against
// the row's +0x24), the magic icon (+0x1fe4), the rage icon (+0x4d4), the player's +0x14 timer (slot 3 cleared at
// its end), the stats copy and the all-upgraded trophy (0x1d)
void player_hud2(u8* p) {
    u8* g = game();
    if (s32(w(g, 0x304)) != -1) return;
    if (u32(w(g, 0x1fe8)) != 2) return;
    u8* c = p8(u32(w(p, 4)));
    const f32 health = f(c, 0x170);
    if (u32(g_00576758) != 0 || (u32(w(H(), 0xa0)) & 8) || health <= 0.0f) {
        game_hud_off2(g, 1);
        return;
    }
    const f32 health_top = f(c, 0x174);
    const f32 magic = f(H(), 0x60);
    const f32 magic_top = f32(s16(*ptr<be<u16>>(rel12(addr_of(gbl()) + 4) + u32(H()[0x87]) * 2)));
    const f32 rage = f(H(), 0x64);
    const f32 rage_top = f32(s16(*ptr<be<u16>>(rel12(addr_of(gbl()) + 8) + u32(H()[0x88]) * 2)));
    const u32 orbs = w(H(), 0x70);

    // the hit volumes' moves: all with their definition's flag 8 (or none) let the values decide
    bool quiet = true;
    {
        u8* head = p8(u32(w(c, 0x1c0)) + 0xa8);
        u32 bits = 8;
        for (u8* n = p8(u32(w(head, 0))); n != head; n = p8(u32(w(n, 0))))
            bits &= p8(u32(w(p8(u32(w(n, 8))), 0x6c)))[4];
        if (p8(u32(w(head, 0))) != head) quiet = bits != 0;
    }
    const bool same = quiet && f32(f(H(), 0x6c)) == 0.0f && !(u32(w(H(), 0xa0)) & 0x20) &&
                      s32(H()[0x93]) == s32(w(HX(), 0x4b4)) && health == f32(f(HX(), 0x4b8)) &&
                      health_top == f32(f(HX(), 0x4bc)) && magic == f32(f(HX(), 0x4c0)) &&
                      magic_top == f32(f(HX(), 0x4c4)) && rage == f32(f(HX(), 0x4c8)) &&
                      rage_top == f32(f(HX(), 0x4cc)) && s32(orbs) == s32(w(HX(), 0x4d0));
    if (!same) {
        w(HX(), 0x4b4) = u32(H()[0x93]);
        f(HX(), 0x4bc) = health_top;
        f(HX(), 0x4c4) = magic_top;
        f(HX(), 0x4cc) = rage_top;
        f(HX(), 0x4b8) = health;
        f(HX(), 0x4c0) = magic;
        f(HX(), 0x4c8) = rage;
        w(HX(), 0x4d0) = orbs;
        f(p, 0x180) = f(gbl(), 0x20);
        w(H(), 0xa0) = u32(w(H(), 0xa0)) | 0x20u;
    } else if (u32(w(game(), 0x1ff0)) == 0) {
        f(p, 0x180) = 0.0f;
    } else if (const f32 t = f(p, 0x180); t > 0.0f) {
        const f32 left = t - f32(g_0056bafc[0]) * f32(g_0056baf0);
        f(p, 0x180) = left;
        if (left <= 0.0f && u32(w(game(), 0x1ff0)) != 0) meter_bar_hide(game());
    }

    bool raised = false;
    if (u32(w(H(), 0xa0)) & 0x40) {
        g = game();
        if (hero_hud_changed2(p) && u32(w(g, 0x1ff0)) == 0 && u32(w(g, 0x1fa4)) == 0) {
            w(g, 0x1ff0) = 1u;
            w(g, 0x308) = 1u;
            raised = true;
            redraw(g);
            w(g, 0x1ff8) = 0u;
            w(g, 0x1ff4) = 0u;
        }
    } else if (u32(w(game(), 0x1ff0)) != 0) {
        meter_bar_hide(game());
    }
    w(H(), 0xa0) = u32(w(H(), 0xa0)) & ~0x20u;

    set_value(0x14, trunc_s32(health), 0x30c);    // health
    set_value(0x18, trunc_s32(magic), 0x310);     // magic
    set_value(0x1c, trunc_s32(rage), 0x314);      // the third bar
    set_value(0x234, s32(orbs), 0x318);           // red orbs
    g = game();
    const u32 lit = f32(f(H(), 0x6c)) != 0.0f ? 1u : 0u;
    if (u32(w(g, 0x1ff4)) != lit) {
        w(g, 0x310) = lit;
        w(g, 0x1ff4) = lit;
        redraw(g);
    }

    // the rage meter
    const s32 rage_now = trunc_s32(f(H(), 0x68));
    u8* row = p8(rel12(addr_of(gbl()) + 0xbc) + u32(H()[0x8a]) * 0x50);
    be<s32> pct;
    pct = 0;
    const s32 level = table_level2(row, trunc_s32(f(p, 0x28)), &pct);
    if (level >= 0) {
        const s32 n = s32(u32(w(row, 0x3c)) & 0xfff);
        if (n > 1) pct = (level * 100 + s32(pct)) / (n - 1);
    }
    g = game();
    u32 show, icon, maxed = 0;
    const bool menu = u32(w(g, 0x1fa0)) != 0 || u32(w(g, 0x1f9c)) != 0;
    if (u32(w(H(), 0xa0)) & 0x200) {
        show = menu ? 0u : 1u;
        maxed = 1;
        icon = f32(f(row, 0x24)) > f32(rage_now) ? 2u : 0u;
    } else {
        show = 0;
        if (!menu && u32(w(g, 0x1ff0)) != 0 && rage_now > 0 && (u32(w(H(), 0x54)) & 0x200)) show = 1;
        icon = f32(f(row, 0x24)) > f32(rage_now) ? 1u : 0u;
    }
    if (u32(w(g, 0x424)) != show || s32(w(g, 0x38)) != rage_now) {
        w(g, 0x38) = u32(rage_now);
        w(g, 0x424) = show;
        w(g, 0x348) = show;
        redraw(g);
    }
    g = game();
    if (u32(w(g, 0x428)) != icon) {
        w(g, 0x428) = icon;
        w(g, 0x34c) = icon;
        redraw(g);
    }
    g = game();
    if (u32(w(g, 0x42c)) != maxed) {
        w(g, 0x42c) = maxed;
        w(g, 0x350) = maxed;
        redraw(g);
    }
    g = game();
    if (!(u32(w(g, 0x430)) == 2 && s32(w(g, 0x3c)) == level + 1 && s32(w(g, 0x40)) == s32(pct))) {
        w(g, 0x3c) = u32(level + 1);
        w(g, 0x40) = u32(s32(pct));
        w(g, 0x430) = 2u;
        w(g, 0x354) = 2u;
        redraw(g);
    }

    // the magic icon: magic m shows as 2 (m + 2), less 1 when it can be cast
    s32 pick = 0;
    if (const u32 m = H()[0x93]; m != 0) {
        pick = s32(m + 2);
        be<u32> ready;
        magic_ready2(p, &ready);
        pick = pick * 2 - (u32(ready) != 0 ? 1 : 0);
    }
    g = game();
    if (raised || s32(w(g, 0x1fe4)) != pick) {
        w(g, 0x320) = u32(pick);
        w(g, 0x1fe4) = u32(pick);
        redraw(g);
    }
    g = game();
    if (u32(w(g, 0x1ff0)) != 0) {
        const u32 a0 = w(H(), 0xa0);
        const u32 on = ((a0 & 0x7c00u) != 0) != ((a0 & 0x8000u) != 0) ? 1u : 0u;
        if (u32(w(HX(), 0x4d4)) != on) {
            w(HX(), 0x4d4) = on;
            w(g, 0x328) = on;
            redraw(g);
        }
    }
    if (const f32 t = f(p, 0x14); t > 0.0f) {
        const f32 left = t - f32(g_0056baec);
        f(p, 0x14) = left;
        if (left <= 0.0f) hud_slot_set2(3, 0);
    }
    hero_hud_sync2(p);
    if (hero_all_upgraded2(addr_of(p))) platform::trophy_unlock(0x1d);
}

}  // namespace gowc::game
