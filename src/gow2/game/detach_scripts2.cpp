// SuperMedo God of War Collection PC - decompiled GOW2: the one-shot creature scripts (registered in tmove2.cpp):
// SCR_ResetHUD, SCR_ClearVelocity, SCR_TrigCustIfTarLost, SCR_DetachFromWall / Ceiling / Grapple / Rope,
// SCR_AllowOffScreen, SCR_PlayReplace, SCR_EnterFlight, SCR_ExitFlight (each ends itself, +0x2a = -1, on its first
// run), SCR_Teleport and SCR_FleeceIsActive (runs on).
#include <cstdio>

#include "gow1/engine/c4_object.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/util_rng.h"
#include "gow1/engine/object.h"
#include "gow1/game/hfsm.h"

extern "C" {
extern gowc::be<gowc::u32> g_00577518;   // the object handle table (12-byte entries from +8: handle, instance, object)
extern gowc::be<gowc::u32> g_00577658;   // the hero state flags
extern gowc::be<gowc::u32> g_0058bb38;   // the SCR_FleeceIsActive count
extern gowc::be<gowc::u32> g_00577968;   // the player (+4 its creature)
}

namespace gowc::engine {
s32 enemy_levels2(u32 any, be<u32>* out);                                  // 0x44f64 (enemy1_2.cpp)
void* waypoint_find_in2(const char* name, s32 count, const be<u32>* levels);   // 0x2bd4bc (enemy1_2.cpp)
void message_post2(ObjClass* sys, void* instance, const void* msg);   // 0x2347b4 (post_office.cpp)
}

namespace gowc::game {
void hud_slot_set2(u32 slot, s32 v);       // 0xb3e38 (player_hud2.cpp)
void creature_helper_c_lost2(u8* c);       // 0xa5c28 (creature2.cpp)
void creature_drop_rope2(u8* c, u32 stand);   // 0xac2cc (creature2.cpp)
void anim_ctl_play_now2(u8* ctl, u32 hash);  // 0xce45c (hit_volume2.cpp)
void creature_release2(u8* c, u32 wake);     // 0x9e9c8 (creature2.cpp)

namespace {
be<u32>& w(void* base, u32 off) { return *reinterpret_cast<be<u32>*>(static_cast<u8*>(base) + off); }
u8* p8(u32 a) { return ptr<u8>(a); }
u8* handle_obj(u32 h) {
    if (h & 0xe0000000u) return nullptr;
    u8* e = p8(u32(g_00577518) + 8 + (h & 0x1ff) * 12);
    return u32(w(e, 0)) == h ? p8(w(e, 8)) : nullptr;
}
void done(u8* o) { *reinterpret_cast<be<u16>*>(o + 0x2a) = 0xffffu; }
}  // namespace

// @gow2 000ae3f8  the creature lets go of a wall: +0x368 bit 0x10, +0x324 4, kind 8 (+0x168's low half)
void creature_wall_release2(u8* c) {
    w(c, 0x368) = u32(w(c, 0x368)) | 0x10u;
    *reinterpret_cast<be<f32>*>(c + 0x324) = 4.0f;   // TOC 0x53ad18
    w(c, 0x168) = (u32(w(c, 0x168)) & 0xffff0000u) | 8u;
}

// @gow2 000ae420  the creature lets go of a ceiling: kind 8 (+0x168's low half)
void creature_ceiling_release2(u8* c) { w(c, 0x168) = (u32(w(c, 0x168)) & 0xffff0000u) | 8u; }

// @gow2 0011cd10  SCR_ResetHUD: HUD slot 3 (the button prompt) cleared
void scr_reset_hud2(engine::C4Obj* co) {
    hud_slot_set2(3, 0);
    done(reinterpret_cast<u8*>(co));
}

// @gow2 000f0710  SCR_ClearVelocity: the script creature's velocity (+0xe0) zeroed
void scr_clear_velocity2(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    if (u8* c = handle_obj(w(o, 0x64))) {
        for (u32 i = 0; i < 0x10; i += 4) w(c, 0xe0 + i) = 0u;
    }
    done(o);
}

// @gow2 000f0704  SCR_TrigCustIfTarLost: nothing (ends at once)
void scr_trig_cust_if_tar_lost2(engine::C4Obj* co) { done(reinterpret_cast<u8*>(co)); }

// @gow2 000f0820  SCR_DetachFromWall
void scr_detach_from_wall2(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    if (u8* c = handle_obj(w(o, 0x64))) creature_wall_release2(c);
    done(o);
}

// @gow2 000f0a10  SCR_DetachFromCeiling
void scr_detach_from_ceiling2(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    if (u8* c = handle_obj(w(o, 0x64))) creature_ceiling_release2(c);
    done(o);
}

// @gow2 000f096c  SCR_DetachFromGrapple: the creature loses what its helper held (0xa5c28)
void scr_detach_from_grapple2(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    if (u8* c = handle_obj(w(o, 0x64))) creature_helper_c_lost2(c);
    done(o);
}

// @gow2 000f08c4  SCR_DetachFromRope: the creature drops off its rope, standing
void scr_detach_from_rope2(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    if (u8* c = handle_obj(w(o, 0x64))) creature_drop_rope2(c, 1);
    done(o);
}

// @gow2 0012008c  SCR_AllowOffScreen's release: the creature's +0x5b8 back to 0 (no creature: the PS3 writes address
// 0x5f0; skipped here)
void allow_off_screen_release2(engine::C4Obj* co) {
    if (u8* c = handle_obj(w(reinterpret_cast<u8*>(co), 0x64))) w(c, 0x5b8) = 0u;
}

// @gow2 00120350  SCR_AllowOffScreen: the creature's +0x5b8 set (it may act off screen) until the release
void scr_allow_off_screen2(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    if (u8* c = handle_obj(w(o, 0x64))) w(c, 0x5b8) = 1u;   // (no creature: the PS3 writes address 0x5f0)
    done(o);
    *reinterpret_cast<bfn<void(engine::C4Obj*)>*>(o + 0x48) = allow_off_screen_release2;
}

// @gow2 000f0ab4  SCR_PlayReplace: the creature's controller (vt slot 13) plays the template's (+0x6c) animation
// +0x14 at once
void scr_play_replace2(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    if (u8* c = handle_obj(w(o, 0x64))) {
        if (u8* t = p8(w(o, 0x6c))) anim_ctl_play_now2(engine::vcall<u8*>(c, 13), w(t, 0x14));
    }
    done(o);
}

// @gow2 0013fd84  (GOW1 scr_un_freeze 0xfc178) the player's creature drops what it carries: message 0x40c (no
// arguments) posted through class 19 to its instance, then the creature released (woken)
void player_unfreeze2() {
    u8* c = p8(w(p8(u32(g_00577968)), 4));
    engine::HfsmMsg m{};
    m.type = 0x40c;
    engine::message_post2(engine::obj_class_by_index(19), p8(w(c, 4)), &m);
    creature_release2(c, 1);
}

// @gow2 0013fdf8  SCR_UnFreeze (the object is not used, nor ended)
void scr_un_freeze2(engine::C4Obj*) { player_unfreeze2(); }

// @gow2 000fde28  SCR_SetFlightHeight: the creature's flight block (+0x1b0) gets +0x70 = the data's (+0x6c) +0x10
// times 16
void scr_set_flight_height2(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    if (u8* c = handle_obj(w(o, 0x64))) {
        const f32 h = *reinterpret_cast<be<f32>*>(p8(w(o, 0x6c)) + 0x10);
        *reinterpret_cast<be<f32>*>(p8(w(c, 0x1b0)) + 0x70) = h * 16.0f;
    }
    done(o);
}

// @gow2 000fdea8  SCR_EnterFlight: the creature flies: +0x36c 4, kind 0x40 (+0x168's low half), +0x16c bit 0x800
void scr_enter_flight2(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    if (u8* c = handle_obj(w(o, 0x64))) {
        w(c, 0x36c) = 4u;
        w(c, 0x168) = (u32(w(c, 0x168)) & 0xffff0000u) | 0x40u;
        w(c, 0x16c) = u32(w(c, 0x16c)) | 0x800u;
    }
    done(o);
}

// @gow2 000fdb98  SCR_ExitFlight: +0x16c bit 0x800 off, kind 8, +0x36c bit 4 off
void scr_exit_flight2(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    if (u8* c = handle_obj(w(o, 0x64))) {
        w(c, 0x16c) = u32(w(c, 0x16c)) & ~0x800u;
        w(c, 0x168) = (u32(w(c, 0x168)) & 0xffff0000u) | 8u;
        w(c, 0x36c) = u32(w(c, 0x36c)) & ~4u;
    }
    done(o);
}

// @gow2 000f0790  SCR_FleeceIsActive's release: the last one out (the count 0x58bb38 back to 0) clears the hero state's
// 0x20000 when the creature has +0x16c bit 0x200000 (no creature: the PS3 reads address 0x16c; skipped here)
void fleece_active_release2(engine::C4Obj* co) {
    const u32 n = u32(g_0058bb38) - 1;
    g_0058bb38 = n;
    if (n) return;
    u8* c = handle_obj(w(reinterpret_cast<u8*>(co), 0x64));
    if (c && (u32(w(c, 0x16c)) & 0x200000u)) g_00577658 = u32(g_00577658) & ~0x20000u;
}

// @gow2 000f11a4  SCR_FleeceIsActive (runs on): the first run counts itself in (0x58bb38) and sets the release; each
// run sets the hero state's 0x20000 while the creature has +0x16c bit 0x200000
void scr_fleece_is_active2(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    if (!(u32(*reinterpret_cast<be<u16>*>(o + 0x2c)) & 0x4000)) {
        *reinterpret_cast<be<u16>*>(o + 0x2c) = 0x4000u;
        *reinterpret_cast<bfn<void(engine::C4Obj*)>*>(o + 0x48) = fleece_active_release2;
        g_0058bb38 = u32(g_0058bb38) + 1;
    }
    u8* c = handle_obj(w(o, 0x64));
    if (c && (u32(w(c, 0x16c)) & 0x200000u)) g_00577658 = u32(g_00577658) | 0x20000u;
}

// @gow2 000fdc38  SCR_Teleport: the creature put (its vt slot 5, a matrix) at a random point of the "Site%d" waypoint
// (the template's (+0x6c) s16 +0x14) found in the levels, turned about y by the template's +0x18 degrees (no creature:
// the PS3 reads address 0; skipped here)
void scr_teleport2(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    u8* c = handle_obj(w(o, 0x64));
    u8* t = p8(w(o, 0x6c));
    char name[0x28];
    std::snprintf(name, sizeof name, "Site%d", s32(s16(u16(*reinterpret_cast<be<u16>*>(t + 0x14)))));
    be<u32> levels[10] = {};
    const s32 n = engine::enemy_levels2(1, levels);
    u8* wp = static_cast<u8*>(engine::waypoint_find_in2(name, n, levels));
    const s32 k = engine::rng_below(&engine::g_rng, w(p8(w(wp, 0x20)), 0x2c));
    engine::Vec4 p;
    engine::waypoint_point(&p, wp, u16(k));
    engine::Mat4 m{};
    m.m[0] = m.m[5] = m.m[10] = m.m[15] = 1.0f;
    const f32 deg = *reinterpret_cast<be<f32>*>(t + 0x18);
    engine::mat_rotate_y(&m, deg / 360.0f * 6.28318548f);   // TOC 0x53be58, 0x53be5c
    m.m[15] = 1.0f;
    m.m[12] = f32(p.x);
    m.m[13] = f32(p.y);
    m.m[14] = f32(p.z);
    if (c) engine::vcall<void>(c, 5, &m);
    done(o);
}

}  // namespace gowc::game
