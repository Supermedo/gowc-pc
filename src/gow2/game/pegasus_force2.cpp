// SuperMedo God of War Collection PC - decompiled GOW2: SCR_PegasusForceHero (registered in tmove2.cpp). A one-shot
// script object: the player's hit-volume set is made to follow the screen object's set (the Pegasus ride), the two
// sets tied to each other unless they already are.
#include <bit>
#include <initializer_list>
#include <cmath>

#include "gow1/engine/c4_object.h"
#include "gow1/engine/object.h"
#include "gow1/game/hfsm.h"
#include "gow1/render/video.h"

extern "C" {
extern gowc::be<gowc::u32> g_00577968;   // the player (+4 its creature)
extern gowc::u8 g_0056bc90[0x30];        // a constants block (+0x28 the far distance)
extern gowc::be<gowc::u32> g_00577518;   // the handle table (12-byte entries from +8: handle, instance, object)
extern gowc::u8 g_005775b8[0x3b4];       // the hero state
extern gowc::be<gowc::u32> g_00576790;   // the "GBL_Global" block
extern gowc::u8 g_0058b9e4[0x40];        // the two matrices the blades' chain starts from (blades2.cpp)
extern gowc::u8 g_0058ba24[0x40];
}

namespace gowc::engine {
void message_post2(ObjClass* sys, void* instance, const void* msg);   // 0x2347b4 (post_office.cpp)
f32 obj_time_rate2(ObjHdr* o, s32 group);   // 0x24be88
u32 anim_play_clip2(f32 blend, Obj* anim, u32 clip, be<u32>* out, u32 max, s32 a, s32 b);   // 0x20f384 (model2.cpp)
}

namespace gowc::game {
u8* screen_obj2();                    // 0x11f528 (camera_object2.cpp)
void lock_on_clear2(u8* s, f32 v);    // 0x11fc64 (camera_object2.cpp)
u8* hit_volumes_tied2(u8* hv);        // 0xe4f54 (move_events2.cpp)
void move_events2(u8* m);             // 0xea0ec (move_events2.cpp)
void hv_follow_set2(u8* hv, u8* set);   // 0xec424 (hit_volume2.cpp)
void move_cmd_add2(u8* hv, u8* o);                    // 0xe4bc8 (play_fx2.cpp)
void move_cmd_remove2(u8* hv, u8* o);                 // 0xe4aa4 (play_fx2.cpp)
u8* move_cmd_find_like2(u8* hv, u8* o, u32 flags);    // 0xe4800 (play_fx2.cpp)
void actor_sleep_tree2(u8* a);                        // 0x65c4c (creature2.cpp)
void actor_tree_deactivate_20_2(u8* a);               // 0x66310 (creature2.cpp)
void wind_source_remove2(s32 id);                     // 0x233930 (wind2.cpp)
u8* move_event_pick2(u8* m, s32 kind, u32 tgt, s32 tmove, s32 tcls, s32 thp, u32 want);   // 0xe6a78 (hit_volume2.cpp)
void move_queue2(f32 t, u8* m, u8* e);                // 0xe3aa8 (hit_volume2.cpp)
void magic_spend2(u8* p, f32 v);                      // 0x8cc6c (hero_stats2.cpp)
s32 anim_record_find_name2(u8* record, const char* name, s32 any_kind);   // 0x224db8 (chest2.cpp)
void actor_tree_activate_20_2(u8* a);                 // 0x666a8 = 0x664dc (creature2.cpp)
void hero_magic_level_set2(u8* p, u32 level);         // 0x89b34 (hero_stats2.cpp)
void hero_effect_off2(u8* p);                         // 0x8a48c (hero_stats2.cpp)
void hero_effect_on2(u8* p);                          // 0x8a444 (hero_stats2.cpp)
void camera_shake_reset2();                           // 0x28da0c

namespace {
be<u32>& w(u32 base, u32 off) { return *ptr<be<u32>>(base + off); }
u8* p8(u32 a) { return ptr<u8>(a); }
u32 a32(const void* p) { return addr_of(p); }
f32 rf(u32 base, u32 off) { return *ptr<be<f32>>(base + off); }
void wf(u32 base, u32 off, f32 v) { *ptr<be<f32>>(base + off) = v; }
// the object a script object's handle (+0x64) names (0: none or gone)
u32 handle_object(u32 o) {
    const u32 hd = w(o, 0x64);
    if ((hd & 0xe0000000u) != 0) return 0;
    const u32 e = u32(g_00577518) + 8 + (hd & 0x1ff) * 12;
    if (u32(w(e, 0)) != hd) return 0;
    return w(e, 8);
}
}  // namespace

// @gow2 001202d4  SCR_PegAINoAccel: the handle's (+0x64) object gets bit 2 of its +0x5ac (written as -0x38 +0x5e4).
// Runs each frame (does not end). (The PS3 code ors into address 0x5e4 when the handle is gone; skipped here.)
// Checked against the asm.
void scr_peg_ai_no_accel2(engine::C4Obj* co) {
    const u32 ob = handle_object(a32(co));
    if (ob == 0) return;
    w(ob - 0x38, 0x5e4) = u32(w(ob - 0x38, 0x5e4)) | 4u;
}

// @gow2 0011fd44  SCR_PegasusLockOnClear: with a screen object, its lock-on cleared (lock_on_clear2) with the
// data's (+0x6c) +0x10. Checked against the asm.
void scr_pegasus_lock_on_clear2(engine::C4Obj* co) {
    if (u8* s = screen_obj2()) lock_on_clear2(s, rf(w(a32(co), 0x6c), 0x10));
}

// @gow2 00120614  SCR_PegasusExitLockOn: message 0x401 (no arguments) posted through class 19 to the handle's
// (+0x64) object's +4 (written as -0x38 +0x3c); the object ends (+0x2a = -1). (The PS3 code reads address 0x3c
// when the handle is gone; no post here.) Checked against the asm.
void scr_pegasus_exit_lock_on2(engine::C4Obj* co) {
    if (const u32 ob = handle_object(a32(co))) {
        engine::HfsmMsg m{};
        m.type = 0x401;
        engine::message_post2(engine::obj_class_by_index(19), p8(w(ob - 0x38, 0x3c)), &m);
    }
    co->delay = -1;
}

// @gow2 00120af8  SCR_StopPegasus: the object ends (+0x2a = -1) and the screen object's +0x3c object gets
// +0x108 = 0.001. Checked against the asm.
void scr_stop_pegasus2(engine::C4Obj* co) {
    co->delay = -1;
    wf(w(a32(screen_obj2()), 0x3c), 0x108, 0.001f);
}

// @gow2 00121ad8  SCR_PegasusForceHero: with the screen object's set (hvS: its object +0x1c0) and the player's
// (hvP), when hvP has a move with a set table (+0xb0 -> +0x6c) and hvS's move names a set (+0xb0 -> +0x68, a
// self-relative word) whose id (+0xc) differs from hvP's: unless hvS is tied already (hit_volumes_tied2), or its
// moves (the creature's +0x30 -> +0x168 bit 0x2000 clear: each ring +0xa8 member's move brought to this frame,
// move_events2) or any of them (+0x44 -> +0x5c, members +0x2b0) hold bit 0x400000, the two creatures are tied:
// the tied creature's set takes the player's instance's first live handle, hvP takes hvS's tie (+0x4c) (both
// skipped when the tied creature is the player's) and hvS is untied; then hvP follows that set. The object ends
// (+0x2a = -1). Checked against the asm.
void scr_pegasus_force_hero2(engine::C4Obj* co) {
    const u32 pc = w(u32(g_00577968), 4);   // the player's creature
    const u32 hs = w(w(a32(screen_obj2()), 4), 0x1c0);
    const u32 hp = w(pc, 0x1c0);
    u32 set = 0;
    if (const u32 m = w(hs, 0xb0)) set = w(m, 0x68);
    u8* tied = hit_volumes_tied2(p8(hs));
    const u32 mp = w(hp, 0xb0);
    const u32 tp = mp ? u32(w(mp, 0x6c)) : 0u;
    if (tp != 0) {
        const u32 rel = set ? u32(w(set, 0)) : 0u;   // (the PS3 code reads address 0 when hvS has no move)
        const u32 entry = rel ? rel + set : 0u;
        if (rel != 0 && entry != 0 && u32(w(tp, 0xc)) != u32(w(entry, 0xc))) {
            bool follow_only = tied == nullptr;
            if (!follow_only) {
                const u32 head = hs + 0xa8;
                if ((u32(w(w(hs, 0x30), 0x168)) & 0x2000) == 0) {
                    for (u32 n = w(head, 0); n != head; n = w(n, 0)) {
                        const u32 o = w(n, 8);
                        const u32 frame = ::gowc::render::g_video.frame;
                        if (u32(w(o, 0x50)) != frame) {
                            w(o, 0x50) = frame;
                            move_events2(p8(o));
                        }
                    }
                }
                u32 hold = u32(w(w(hs, 0x44), 0x5c)) & 0x400000u;
                for (u32 n = w(head, 0); n != head; n = w(n, 0)) hold |= u32(w(w(n, 8), 0x2b0)) & 0x400000u;
                if (hold != 0) follow_only = true;
            }
            if (!follow_only) {
                if (pc != a32(tied)) {
                    u8* t = hit_volumes_tied2(p8(hs));
                    const u32 th = w(a32(t), 0x1c0);
                    u32 h = 0;
                    if (const u32 ring = w(w(pc, 4), 0xf4)) {
                        for (u32 n = w(ring, 0); n != ring; n = w(n, 0))
                            if ((u32(w(n, 8)) & 0xe0000000u) == 0) {
                                h = w(n, 8);
                                break;
                            }
                    }
                    w(th, 0x4c) = h;
                    w(hp, 0x4c) = u32(w(hs, 0x4c));
                }
                w(hs, 0x4c) = 0u;
            }
            hv_follow_set2(p8(hp), p8(set));
        }
    }
    *reinterpret_cast<be<u16>*>(reinterpret_cast<u8*>(co) + 0x2a) = 0xffffu;
}

// @gow2 00125118  SCR_PegasusTraveler (runs each frame; its record = +0x54 + +0x5c: +0 take the screen object's
// matrix +0x88, +4 its point +0xb8): the script's node (+0x18) gets the screen object's frame: rows (the record's
// +0 clear) up x -forward, up (+0x468), -forward (+0x478) and the position +0x488 (or +0xb8 with +4 set); the
// transform stamp moves on and the node takes it when it has no parent joint (else 0); node +0x108 = +0x698. With
// the screen object's +0x68c bit 4 the node's +0xf8 is cleared and the object ends (+0x2a = -1). Checked against
// the asm.
void scr_pegasus_traveler2(engine::C4Obj* co) {
    const u32 o = a32(co);
    const u32 s = a32(screen_obj2());
    if (s == 0) return;
    const u32 rec = u32(w(o, 0x54)) + u32(w(o, 0x5c));
    const u32 node = w(o, 0x18);
    f32 r0[4], r1[4], r2[4], r3[4];
    if (u32(w(rec, 0)) == 0) {
        const f32 ux = rf(s, 0x468), uy = rf(s, 0x46c), uz = rf(s, 0x470), uw = rf(s, 0x474);
        const f32 fx = -rf(s, 0x478), fy = -rf(s, 0x47c), fz = -rf(s, 0x480), fw = -rf(s, 0x484);
        r0[0] = std::fmaf(fz, uy, -(fy * uz));
        r0[1] = std::fmaf(fx, uz, -(fz * ux));
        r0[2] = std::fmaf(fy, ux, -(fx * uy));
        r0[3] = 0.0f;
        r1[0] = ux, r1[1] = uy, r1[2] = uz, r1[3] = uw;
        r2[0] = fx, r2[1] = fy, r2[2] = fz, r2[3] = fw;
    } else {
        for (u32 i = 0; i < 4; ++i) {
            r0[i] = rf(s, 0x88 + i * 4);
            r1[i] = rf(s, 0x98 + i * 4);
            r2[i] = rf(s, 0xa8 + i * 4);
        }
    }
    const u32 pos = u32(w(rec, 4)) != 0 ? 0xb8u : 0x488u;
    for (u32 i = 0; i < 4; ++i) r3[i] = rf(s, pos + i * 4);
    for (u32 i = 0; i < 4; ++i) {
        wf(node, 0x20 + i * 4, r0[i]);
        wf(node, 0x30 + i * 4, r1[i]);
        wf(node, 0x40 + i * 4, r2[i]);
        wf(node, 0x50 + i * 4, r3[i]);
    }
    const u64 stamp = u64(engine::g_xform_stamp) + 1;
    engine::g_xform_stamp = stamp;
    const bool root = s16(u16(*ptr<be<u16>>(node + 0x60))) == -1;
    *ptr<be<u64>>(node + 0x68) = root ? stamp : 0ull;
    wf(node, 0x108, rf(s, 0x698));
    if (u32(w(s, 0x68c)) & 0x10) {
        w(node, 0xf8) = 0u;
        *reinterpret_cast<be<u16>*>(reinterpret_cast<u8*>(co) + 0x2a) = 0xffffu;
    }
}

// ---- SCR_ProjectileModeOn and SCR_PegasusOffTrack (GOW2's object: +0x3c the frame callback, +0x48 the release)
namespace {
using ObjFn = void(u8*);
void set_fn(engine::C4Obj* co, u32 off, ObjFn* fn) { *reinterpret_cast<bfn<ObjFn>*>(reinterpret_cast<u8*>(co) + off) = fn; }
// the screen object's +0x180 block set to the off-track values (0.1, 1.111, 0.1, 1.111, 0) and its +0x1a4 bits
// 0x100000 and 0x80000 set, in the PS3's order
void off_track_set(u32 s) {
    const u32 a = s + 0x180;
    w(a, 0x10) = 0u;
    wf(a, 8, 0.1f);
    wf(a, 0xc, 1.111f);
    w(s, 0x1a4) = u32(w(s, 0x1a4)) | 0x100000u;
    wf(a, 4, 1.111f);
    wf(a, 0, 0.1f);
    w(s, 0x1a4) = u32(w(s, 0x1a4)) | 0x80000u;
}
}  // namespace

// @gow2 0011f7b4  SCR_ProjectileModeOn each frame: the screen object's +0x68c bit 0x20 kept set
void scr_projectile_mode_run2(u8*) {
    u8* s = screen_obj2();
    w(a32(s), 0x68c) = u32(w(a32(s), 0x68c)) | 0x20u;
}

// @gow2 001201f0  SCR_ProjectileModeOn's release: the object's move command taken off the handle's (+0x64)
// object's set (+0x1c0); unless a like command (flags 6) is still there (with +0x6c set), the screen object's +0x68c
// bit 0x20 cleared
void scr_projectile_mode_release2(u8* o) {
    if (const u32 ob = handle_object(a32(o))) {
        u8* hv = p8(w(ob, 0x1c0));
        move_cmd_remove2(hv, o);
        if (u32(w(a32(o), 0x6c)) != 0 && move_cmd_find_like2(hv, o, 6) != nullptr) return;
    }
    if (u8* s = screen_obj2()) w(a32(s), 0x68c) = u32(w(a32(s), 0x68c)) & ~0x20u;
}

// @gow2 00120bb4  SCR_ProjectileModeOn: the release set, the screen object's +0x68c bit 0x20 set; with +0x6c the
// object becomes a move command of the handle's (+0x64) object's set (+0x1c0); the frame callback installed. (The
// PS3 reads +0x1c0 of address 0 when the handle is gone; skipped here.) Checked against the asm.
void scr_projectile_mode_on2(engine::C4Obj* co) {
    set_fn(co, 0x48, scr_projectile_mode_release2);
    u8* s = screen_obj2();
    w(a32(s), 0x68c) = u32(w(a32(s), 0x68c)) | 0x20u;
    const u32 ob = handle_object(a32(co));
    if (u32(w(a32(co), 0x6c)) != 0 && ob != 0) move_cmd_add2(p8(w(ob, 0x1c0)), reinterpret_cast<u8*>(co));
    set_fn(co, 0x3c, scr_projectile_mode_run2);
}

// ---- SCR_PegasusBoost (the screen object's +0x68c bit 1 boosting, bit 0x40 kept for the release; +0x660 the
// boost's data)
namespace {
// a half float as the PS3 widens it (sign, then the rest shifted into place, over 2^-112)
f32 half_f(u16 h) {
    const u32 bits = (u32(h & 0x8000) << 16) | (u32(h & 0x7fff) << 13);
    return std::bit_cast<f32>(bits) / std::bit_cast<f32>(0x07800000u);
}
}  // namespace

// @gow2 0011fa14  the player spends v magic
void player_magic_spend2(f32 v) { magic_spend2(p8(u32(g_00577968)), v); }

// @gow2 00121974  SCR_PegasusBoost each frame: with the data's +0x34 above 0, once this frame's cost (the GBL's
// +0x224 x the screen object's node's time rate) is at least the hero state's +0x60 (the magic left, it seems),
// the object's move set (+0x68) picks its event 0x1c move; when there is one, the set's +0x2b8 block gets byte 5 = -1, byte 6 = 0, and
// the move is queued (at once, or after the move's +0x12 half float unless its +8 has 0x400). Checked against the asm.
void scr_pegasus_boost_run2(u8* o) {
    const u32 s = a32(screen_obj2());
    if (!(rf(w(a32(o), 0x6c), 0x34) > 0.0f)) return;
    const f32 limit = *reinterpret_cast<be<f32>*>(g_005775b8 + 0x60);
    f32 cost = rf(u32(g_00576790), 0x224);
    cost = cost * engine::obj_time_rate2(ptr<engine::ObjHdr>(u32(w(w(s, 4), 4))), 0);
    if (!(cost >= limit)) return;
    u8* m = p8(w(a32(o), 0x68));
    u8* mv = move_event_pick2(m, 0x1c, 0, -1, -1, -1, 0);
    if (!mv) return;
    m[0x2b8 + 6] = 0;
    m[0x2b8 + 5] = 0xff;
    f32 t = 0.0f;
    if (!(u32(*reinterpret_cast<be<u32>*>(mv + 8)) & 0x400)) t = half_f(*reinterpret_cast<be<u16>*>(mv + 0x12));
    move_queue2(t, m, mv);
}

// @gow2 0011fec8  SCR_PegasusBoost's release: the object's move command taken off the handle's (+0x64) object's set;
// unless a like command (flags 6) is still there (with +0x6c set), the screen object's boost (+0x68c bit 1) ends,
// bit 0x40 back on when it had a boost's data (+0x660). Checked against the asm.
void scr_pegasus_boost_release2(u8* o) {
    if (const u32 ob = handle_object(a32(o))) {
        u8* hv = p8(w(ob, 0x1c0));
        move_cmd_remove2(hv, o);
        if (u32(w(a32(o), 0x6c)) != 0 && move_cmd_find_like2(hv, o, 6) != nullptr) return;
    }
    if (u8* sp = screen_obj2()) {
        const u32 s = a32(sp);
        const u32 had = w(s, 0x660);
        const u32 f = u32(w(s, 0x68c)) & ~1u;
        w(s, 0x68c) = f;
        if (had != 0) w(s, 0x68c) = f | 0x40u;
    }
}

// @gow2 00120490  SCR_PegasusBoost: with data (+0x6c) the object becomes a move command of the handle's (+0x64)
// object's set (+0x1c0); when a like command (flags 6) was there already, this one takes over its release and +0x7c
// and runs scr_pegasus_boost_run2. Otherwise the boost starts: when the screen object is not boosting yet (+0x68c bit
// 1) its +0x660 is cleared and bit 0x40 dropped; +0x660 = the data, the player spends the data's +0x14 magic, the
// boost bit set, and the frame and release installed. (The PS3 reads +0x1c0 of address 0 when the handle is gone and
// +0x14 of address 0 without data; skipped here.) Checked against the asm.
void scr_pegasus_boost2(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    const u32 s = a32(screen_obj2());
    const u32 data = w(a32(o), 0x6c);
    const u32 ob = handle_object(a32(o));
    if (data != 0 && ob != 0) {
        u8* hv = p8(w(ob, 0x1c0));
        move_cmd_add2(hv, o);
        if (u8* like = move_cmd_find_like2(hv, o, 6)) {
            set_fn(co, 0x3c, scr_pegasus_boost_run2);
            w(a32(o), 0x48) = u32(w(a32(like), 0x48));
            w(a32(o), 0x7c) = u32(w(a32(like), 0x7c));
            return;
        }
    }
    const u32 f = w(s, 0x68c);
    if (!(f & 1)) {
        w(s, 0x660) = 0u;
        w(s, 0x68c) = f & ~0x40u;
    }
    w(s, 0x660) = data;
    if (data) player_magic_spend2(rf(data, 0x14));
    w(s, 0x68c) = u32(w(s, 0x68c)) | 1u;
    set_fn(co, 0x3c, scr_pegasus_boost_run2);
    set_fn(co, 0x48, scr_pegasus_boost_release2);
}

// @gow2 0011fa40  the screen object's turbulence switched: its creature (slot 10) plays its "turbulence" clip
// (blend -1, the six handles at +0x6a8 cleared first and given out, mode 6 / 1 / 0), and +0x68c bit 0x800 is
// turned over. Checked against the asm.
void screen_turbulence_toggle2(u8* s) {
    u8* c = p8(engine::vcall<u32>(s, 10));
    u8* anim = p8(w(a32(c), 0x90));
    const s32 clip = anim_record_find_name2(p8(w(a32(anim), 0x1c)), "turbulence", 0);
    auto* out = reinterpret_cast<be<u32>*>(s + 0x6a8);
    for (u32 i = 0; i < 6; ++i) out[i] = 0u;
    engine::anim_play_clip2(-1.0f, reinterpret_cast<engine::Obj*>(anim), u32(clip), out, 6, 1, 0);
    w(a32(s), 0x68c) = u32(w(a32(s), 0x68c)) ^ 0x800u;
}

// @gow2 0012baac  SCR_DismountPegasus: the screen object's +8 cleared; the hero's creature back on foot (+0x168's
// low half 8, its +0xe0 / +0xf0 vectors zero, +0x16c bits 0x6000000 off, its class 0x20 tree on); the turbulence
// switched off when on (+0x68c 0x800); the hero's magic level from the screen object's byte +0x6cc, and with level
// 0 the hero state's +0x60 = the GBL +4 row's half word for the hero's +0x87 level, at most 0; the byte then -1;
// the hero's effect off and on again, the camera shakes reset, the two chain matrices (0x58b9e4 / 0x58ba24) back
// to identity; the object ends. Checked against the asm.
void scr_dismount_pegasus2(engine::C4Obj* co) {
    u8* p = p8(u32(g_00577968));
    u8* s = screen_obj2();
    w(a32(s), 8) = 0u;
    const u32 c = w(a32(p), 4);
    w(c, 0x168) = (u32(w(c, 0x168)) & 0xffff0000u) | 8u;
    for (u32 k = 0; k < 4; ++k) {
        w(c, 0xe0 + 4 * k) = 0u;
        w(c, 0xf0 + 4 * k) = 0u;
    }
    w(c, 0x16c) = u32(w(c, 0x16c)) & ~0x06000000u;
    actor_tree_activate_20_2(p8(c));
    if (u32(w(a32(s), 0x68c)) & 0x800u) screen_turbulence_toggle2(s);
    hero_magic_level_set2(p, s[0x6cc]);
    if (s[0x6cc] == 0) {
        u8* gbl = p8(u32(g_00576790));
        const u32 lk = w(a32(gbl), 4);
        const u32 rows = lk ? a32(gbl) + 4 + u32(s32(lk) >> 12) : 0u;
        f32 v = f32(s16(u16(*ptr<be<u16>>(rows + 2 * u32(g_005775b8[0x87])))));
        if (v > 0.0f) v = 0.0f;
        *reinterpret_cast<be<f32>*>(g_005775b8 + 0x60) = v;
    }
    s[0x6cc] = 0xff;
    hero_effect_off2(p);
    hero_effect_on2(p);
    camera_shake_reset2();
    for (u8* m : {g_0058ba24, g_0058b9e4}) {
        auto* f = reinterpret_cast<be<f32>*>(m);
        for (u32 k = 0; k < 16; ++k) f[k] = (k % 5 == 0) ? 1.0f : 0.0f;
    }
    co->delay = -1;
}

// @gow2 0011f858  SCR_PegasusOffTrack each frame: the screen object's +0x1a4 bit 0x100000 kept set
void scr_pegasus_off_track_run2(u8*) {
    const u32 s = a32(screen_obj2());
    w(s, 0x1a4) = u32(w(s, 0x1a4)) | 0x100000u;
}

// @gow2 0011f7e0  SCR_PegasusOffTrack's release: with a screen object, its +0x68c bit 0x200 cleared and the
// off-track values set again
void scr_pegasus_off_track_release2(u8*) {
    const u32 s = a32(screen_obj2());
    if (s == 0) return;
    w(s, 0x68c) = u32(w(s, 0x68c)) & ~0x200u;
    off_track_set(s);
}

// @gow2 00120b2c  SCR_PegasusOffTrack: the screen object's +0x68c bit 0x200 set and the off-track values set; the
// frame callback and the release installed. Checked against the asm.
void scr_pegasus_off_track2(engine::C4Obj* co) {
    const u32 s = a32(screen_obj2());
    w(s, 0x68c) = u32(w(s, 0x68c)) | 0x200u;
    off_track_set(s);
    set_fn(co, 0x3c, scr_pegasus_off_track_run2);
    set_fn(co, 0x48, scr_pegasus_off_track_release2);
}

// ---- the small Pegasus scripts (the screen object is the Pegasus ride, camera_object2.cpp)

// @gow2 0011fd04  SCR_PegasusConfuseEnemy (runs on): the screen object's confusion time (+0x680) and switch (+0x6c4,
// bit 0 of the data's +0x14) from the data (+0x6c: +0x18 the time)
void scr_pegasus_confuse_enemy2(engine::C4Obj* co) {
    const u32 d = w(a32(co), 0x6c);
    const u32 s = a32(screen_obj2());
    wf(s, 0x680, rf(d, 0x18));
    w(s, 0x6c4) = u32(*p8(d + 0x14) & 1u);
}

// @gow2 0011fd9c  SCR_PegasusBoostCancel (runs on): the screen object keeps the data (+0x660) and its +0x68c gets bit
// 0x40, bit 0 cleared
void scr_pegasus_boost_cancel2(engine::C4Obj* co) {
    const u32 d = w(a32(co), 0x6c);
    const u32 s = a32(screen_obj2());
    w(s, 0x660) = d;
    w(s, 0x68c) = (u32(w(s, 0x68c)) & ~1u) | 0x40u;
}

// @gow2 0011fddc  SCR_PegTurnOffTravelers: the screen object's +0x68c bit 0x10 set; the object ends
void scr_peg_turn_off_travelers2(engine::C4Obj* co) {
    const u32 s = a32(screen_obj2());
    w(s, 0x68c) = u32(w(s, 0x68c)) | 0x10u;
    co->delay = -1;
}

// @gow2 0011fcdc  the Pegasus ride's wind source (+0x690) dropped
void pegasus_wind_off2(u8* s) { wind_source_remove2(s32(w(a32(s), 0x690))); }

// @gow2 0011fe1c  SCR_PegasusWindOff: the ride's wind dropped; the object ends
void scr_pegasus_wind_off2(engine::C4Obj* co) {
    pegasus_wind_off2(screen_obj2());
    co->delay = -1;
}

// @gow2 0011fe58  SCR_VisPegasusOff: the object ends; the ride's actor (+0x38) tree put to sleep and its shadows
// (class 0x20) deactivated, and +0x6c8 set
void scr_vis_pegasus_off2(engine::C4Obj* co) {
    co->delay = -1;
    actor_sleep_tree2(screen_obj2() + 0x38);
    actor_tree_deactivate_20_2(screen_obj2() + 0x38);
    w(a32(screen_obj2()), 0x6c8) = 1u;
}

// @gow2 0011feb0 @gow2 0011febc  SCR_PegAINoConfuse, SCR_BoundBranchOverride: the object ends (nothing else in GOW2)
void scr_pegasus_end_only2(engine::C4Obj* co) { co->delay = -1; }


// ---- SCR_PegasusRam
s32 actor_moves_8000_2(u8* a);                         // 0x62fbc (player_steps2.cpp)
void script_entities_in_sphere2(engine::Vec4 sphere, void (*fn)(u8* instance, void* arg), void* arg);   // 0x1bba8

namespace {
// the ram's search: a segment from the screen object's front (origin, unit direction) with the object's +0x6c
// block (+0x14 the reach, +0x1c the start, +0x18 / +0x20 the radius at the far / near end; x16), the best target's
// squared distance and the target (its object -0x38)
struct RamQuery {
    be<f32> from[4];   // 0x00 (w: the reach / 2, x16)
    be<f32> dir[4];    // 0x10
    be<f32> best;      // 0x20
    be<u32> found;     // 0x24
    be<u32> params;    // 0x28 the object's +0x6c
};
// the first plain handle (top 3 bits clear) in an instance's handle ring (+0xf4), 0 without one
u32 ring_handle(u32 in) {
    const u32 ring = w(in, 0xf4);
    if (!ring) return 0;
    for (u32 l = w(ring, 0); l != ring; l = w(l, 0))
        if (!(u32(w(l, 8)) & 0xe0000000u)) return w(l, 8);
    return 0;
}
}  // namespace

// @gow2 00120d78  the ram's sphere callback for each script instance: its object (the first plain handle of its
// ring, still live), not the screen object's, flagged 0x1000000 (+4 -> +0xec), not moving with 0x8000, with life
// (+0x5a8 -> +0x28 above 0), nearer than the best so far, whose place projects onto the segment (0..1 of its
// length) inside the radius there (near -> far, x16): the new best
void pegasus_ram_test2(u8* in, void* arg) {
    auto* q = static_cast<RamQuery*>(arg);
    const u32 h = ring_handle(a32(in));
    if (h & 0xe0000000u) return;
    const u32 e = u32(g_00577518) + 8 + (h & 0x1ff) * 12;
    if (u32(w(e, 0)) != h) return;
    const u32 ob = w(e, 8);
    if (!ob) return;
    if (u8* s = screen_obj2(); s && a32(s) + 0x38 == ob) return;
    if (!(u32(w(w(ob, 4), 0xec)) & 0x1000000u)) return;
    if (actor_moves_8000_2(p8(ob)) != 0) return;
    const f32 px = rf(ob, 0x80), py = rf(ob, 0x84), pz = rf(ob, 0x88);
    if (!(rf(w(ob - 0x38, 0x5e0), 0x28) > 0.0f)) return;
    const f32 dy = py - f32(q->from[1]), dz = pz - f32(q->from[2]), dx = px - f32(q->from[0]);
    const f32 d2 = std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy));
    if (!(f32(q->best) > d2)) return;
    const u32 pr = q->params;
    const f32 along = std::fmaf(dz, f32(q->dir[2]), std::fmaf(dx, f32(q->dir[0]), dy * f32(q->dir[1])));
    const f32 len = (rf(pr, 0x14) - rf(pr, 0x1c)) * 16.0f;
    const f32 u = along / len;
    if (!(u >= 0.0f) || !(u <= 1.0f)) return;
    const f32 k = len * u;
    const f32 cx = std::fmaf(k, f32(q->dir[0]), f32(q->from[0])) - px;
    const f32 cy = std::fmaf(k, f32(q->dir[1]), f32(q->from[1])) - py;
    const f32 cz = std::fmaf(k, f32(q->dir[2]), f32(q->from[2])) - pz;
    const f32 r = std::fmaf(u, rf(pr, 0x18) - rf(pr, 0x20), rf(pr, 0x20)) * 16.0f;
    if (!(std::fmaf(cz, cz, std::fmaf(cx, cx, cy * cy)) < r * r)) return;
    q->found = ob - 0x38;
    q->best = d2;
}

// @gow2 00120100  SCR_PegasusRam's release: off the handle's object's move commands; unless a like command (6) of
// that set is left (with +0x6c), the screen object's +0x68c bit 0x100 set and the object ends
void scr_pegasus_ram_release2(u8* o) {
    u8* s = screen_obj2();
    if (const u32 ob = handle_object(a32(o))) {
        u8* hv = p8(w(ob, 0x1c0));
        move_cmd_remove2(hv, o);
        if (u32(w(a32(o), 0x6c)) != 0 && move_cmd_find_like2(hv, o, 6) != nullptr) return;
    }
    w(a32(s), 0x68c) = u32(w(a32(s), 0x68c)) | 0x100u;
    reinterpret_cast<engine::C4Obj*>(o)->delay = -1;
}

// @gow2 001220e8  SCR_PegasusRam each frame: a sphere around a segment ahead of the screen object (its -z row,
// made unit; from its place + start x16 along it, the reach x16 long; the sphere at its middle, radius reach x8)
// searched for the nearest target (pegasus_ram_test2, from the far distance 0x56bc90 +0x28). Found: the screen
// object's +0x694 = the target instance's first plain handle, +0x68c bit 0x80 set and 0x100 cleared, the object
// ends and its release set
void scr_pegasus_ram_run2(u8* o) {
    u8* s = screen_obj2();
    const u32 n = a32(s) + 0x38;
    const u32 pr = w(a32(o), 0x6c);
    RamQuery q;
    q.best = *reinterpret_cast<be<f32>*>(g_0056bc90 + 0x28);
    q.found = 0u;
    f32 x = -rf(n, 0x70), y = -rf(n, 0x74), z = -rf(n, 0x78);
    const f32 len = std::sqrt(std::fmaf(z, z, std::fmaf(x, x, y * y)));
    if (len != 0.0f) {
        const f32 k = 1.0f / len;
        x *= k;
        y *= k;
        z *= k;
    }
    q.dir[0] = x;
    q.dir[1] = y;
    q.dir[2] = z;
    q.dir[3] = -rf(n, 0x7c);
    const f32 reach = (rf(pr, 0x14) - rf(pr, 0x1c)) * 16.0f;
    const f32 start = rf(pr, 0x1c) * 16.0f;
    const f32 r = rf(pr, 0x14) * 8.0f;
    const f32 ox = std::fmaf(start, x, rf(n, 0x80)), oy = std::fmaf(start, y, rf(n, 0x84)),
              oz = std::fmaf(start, z, rf(n, 0x88));
    q.from[0] = ox;
    q.from[1] = oy;
    q.from[2] = oz;
    q.from[3] = r;
    q.params = pr;
    const engine::Vec4 sphere{std::fmaf(reach * x, 0.5f, ox), std::fmaf(reach * y, 0.5f, oy),
                              std::fmaf(reach * z, 0.5f, oz), r + 0.0f};
    script_entities_in_sphere2(sphere, pegasus_ram_test2, &q);
    if (!u32(q.found)) return;
    w(a32(s), 0x694) = ring_handle(w(u32(q.found), 0x3c));
    w(a32(s), 0x68c) = (u32(w(a32(s), 0x68c)) | 0x80u) & ~0x100u;
    reinterpret_cast<engine::C4Obj*>(o)->delay = -1;
    set_fn(reinterpret_cast<engine::C4Obj*>(o), 0x48, scr_pegasus_ram_release2);
}

// @gow2 001203e4  SCR_PegasusRam: with the handle's (+0x64) object live, the object becomes a move command of its
// set (+0x1c0) and its frame callback is installed; else it ends
void scr_pegasus_ram2(engine::C4Obj* co) {
    const u32 ob = handle_object(a32(co));
    if (!ob) {
        co->delay = -1;
        return;
    }
    move_cmd_add2(p8(w(ob, 0x1c0)), reinterpret_cast<u8*>(co));
    set_fn(co, 0x3c, scr_pegasus_ram_run2);
}

}  // namespace gowc::game
