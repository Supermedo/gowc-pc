// SuperMedo God of War Collection PC - decompiled GOW2: the sub-weapon script types (registered together by
// scripts_register_13f848 in tmove2.cpp: SCR_ForceAttachment, SCR_EnableSubWeapon, SCR_DisableSubWeapon,
// SCR_SubWeaponToggle, SCR_HideSubWeapon). A script object (class 4, c4_level2.cpp) keeps a handle at +0x64 and its
// definition's data at +0x6c.
#include "gow1/engine/c4_object.h"
#include "gow1/engine/object.h"

extern "C" {
extern gowc::be<gowc::u32> g_00577518;   // the object handle table (12-byte entries from +8: handle, instance, object)
extern gowc::be<gowc::u32> g_00577968;   // the player
extern gowc::be<gowc::u32> g_00577658;   // the hero state flags (0x8000 a sub-weapon toggle asked, 0x7c00 one held)

}

namespace gowc::game {
void hero_weapon_end2(u8* p, s32 drop);     // 0x8b4d4 (hero_stats2.cpp)
void hero_weapon_start2(u8* p, s32 drop);   // 0x8b62c (hero_stats2.cpp)
void hero_weapon_hide2(u8* p, u32 bits);    // 0x8b600 (hero_stats2.cpp)
void hero_weapon_show2(u8* p, u32 bits);    // 0x8b760 (hero_stats2.cpp)
void move_cmd_add2(u8* hv, u8* o);                        // 0xe4bc8 (play_fx2.cpp)
u8* move_cmd_find_like2(u8* hv, u8* o, u32 flags);        // 0xe4800 (play_fx2.cpp)
void move_cmd_remove2(u8* hv, u8* o);                     // 0xe4aa4 (play_fx2.cpp)
void move_queue_check_item2(u8* m);                       // 0xe48e0 (hit_volume2.cpp)

namespace {
template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }
be<u32>& w(void* base, u32 off) { return at<be<u32>>(base, off); }
u8* p8(u32 a) { return ptr<u8>(a); }
u8* handle_obj(u32 h) {
    if (h & 0xe0000000u) return nullptr;
    u8* e = p8(u32(g_00577518) + 8 + (h & 0x1ff) * 12);
    return u32(w(e, 0)) == h ? p8(w(e, 8)) : nullptr;
}
}  // namespace

// @gow2 0013fbfc  SCR_ForceAttachment's run: the creature of the handle (+0x64) gets the attachment mode of the
// data (+0x6c: +0x14 which hand kind, 1 the kind-0 hand / 2 the kind-1 hand; +0x15 the mode 0..2) forced on its
// aura's hand (slot 14, +8; the hand's kind is its record's +0x20) and kept (flag 4, blades_frame2.cpp
// hand_pick_mode2). The PS3 tests the same hand (+8) twice.
void scr_force_attachment_run2(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    u8* c = handle_obj(w(o, 0x64));
    if (!c) return;
    const u8* data = p8(w(o, 0x6c));
    u8* aura = p8(engine::vcall<u32>(c, 14));
    for (int k = 0; k < 2; ++k) {
        u8* hand = p8(w(aura, 8));
        if (!hand) continue;
        const u8 kind = p8(w(hand, 4))[0x20];
        const bool match = (kind == 1 && data[0x14] == 2) || (kind == 0 && data[0x14] == 1);
        if (!match) continue;
        const u8 mode = data[0x15];
        if (mode <= 2) at<be<u16>>(hand, 0x16) = mode;
        w(hand, 0x1c) = u32(w(hand, 0x1c)) | 4u;
    }
}

// @gow2 0013f8b4  SCR_EnableSubWeapon's run: the held item taken up (0x8b62c), the toggle request (hero flag 0x8000)
// dropped, and the object never runs again (+0x2a -1)
void scr_enable_sub_weapon_run2(engine::C4Obj* co) {
    hero_weapon_start2(p8(u32(g_00577968)), 1);
    g_00577658 = u32(g_00577658) & ~0x8000u;
    at<be<s16>>(co, 0x2a) = -1;
}

// @gow2 0013fadc  SCR_DisableSubWeapon's run: the held item ended (0x8b4d4), the toggle request dropped, never again
void scr_disable_sub_weapon_run2(engine::C4Obj* co) {
    hero_weapon_end2(p8(u32(g_00577968)), 1);
    g_00577658 = u32(g_00577658) & ~0x8000u;
    at<be<s16>>(co, 0x2a) = -1;
}

// @gow2 0013fa3c  SCR_SubWeaponToggle's run: with a player and a toggle asked (hero flag 0x8000), the held item ends
// when one is held (0x7c00) or is taken up otherwise; the request dropped, then the move at +0x68 checks its queue
void scr_sub_weapon_toggle_run2(engine::C4Obj* co) {
    u8* p = p8(u32(g_00577968));
    if (!p) return;
    const u32 fl = g_00577658;
    if (!(fl & 0x8000)) return;
    if (fl & 0x7c00) hero_weapon_end2(p, 1);
    else hero_weapon_start2(p, 1);
    g_00577658 = u32(g_00577658) & ~0x8000u;
    move_queue_check_item2(p8(w(co, 0x68)));
}

// @gow2 0013fb34  SCR_HideSubWeapon's release: its entry taken off the creature's command ring (+0x1c0, 0xe4aa4); with
// no other SCR_HideSubWeapon left on it (the same type hash), the held item shown again (hero flag 0x4000 cleared)
void scr_hide_sub_weapon_release2(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    u8* c = handle_obj(w(o, 0x64));
    if (!c) return;
    u8* hv = p8(w(c, 0x1c0));
    move_cmd_remove2(hv, o);
    if (!move_cmd_find_like2(hv, o, 2)) hero_weapon_show2(p8(u32(g_00577968)), 0x4000);
}

// @gow2 0013f90c  SCR_HideSubWeapon's run: unless another SCR_HideSubWeapon is on the creature's command ring (the
// handle at +0x64; +0x1c0, the same type hash), the held item hidden (hero flag 0x4000, 0x8b600); then it never runs
// again (+0x2a -1), its release (+0x48) is 0x13fb34 and it joins the ring. (The PS3 reads +0x1c0 of address 0 for a
// stale handle; that never happens there, as it would fault.)
void scr_hide_sub_weapon_run2(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    u8* c = handle_obj(w(o, 0x64));
    if (!c) return;
    u8* hv = p8(w(c, 0x1c0));
    if (!move_cmd_find_like2(hv, o, 2)) hero_weapon_hide2(p8(u32(g_00577968)), 0x4000);
    at<be<s16>>(o, 0x2a) = -1;
    at<bfn<void(engine::C4Obj*)>>(o, 0x48) = scr_hide_sub_weapon_release2;
    move_cmd_add2(hv, o);
}

}  // namespace gowc::game
