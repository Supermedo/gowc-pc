// SuperMedo God of War Collection PC - decompiled GOW2: small script pieces: SCR_AresSky's state
// and frame (GOW1 rope anim_random_clip_reset / anim_random_clip with GOW2's child slots), SCR_MedusaHeadBomb's and
// SCR_MedusaHeadFlash's runs, SCR_HermesBeam's state. Each checked against the asm.
#include "gowc/types.h"
#include <cstdint>
#include "gow1/engine/c4_object.h"
#include "gow1/engine/object.h"
#include "gow1/engine/model.h"
#include "gow1/engine/util_rng.h"
#include "gow1/engine/world_level.h"
#include "engine/game/obj_handles.h"
#include "engine/mem/heap.h"
#include "gow2/engine/coll2.h"

extern "C" {
extern gowc::be<gowc::u32> g_00577968;    // the player
extern gowc::be<gowc::u32> g_00577518;    // the object handle table
extern gowc::be<gowc::u32> g_00576790;    // the "GBL_Global" block
extern gowc::be<gowc::u32> g_007eec74[];  // the instances' child-list slots by class
extern gowc::be<gowc::u32> g_006b9ce8;    // the default collision level
extern gowc::u8 g_005775b8[0x3b4];        // the hero state (+0x54 flags)
extern gowc::u8 g_0058da44[0x3c];         // the time bar's state (fates_bar2.cpp): +8 the beam holders' list
extern gowc::u8 g_0058db78[0x28];         // the Medusa magic's state (+0x24 the scripts holding it)
}
namespace gowc::game { void arrow_event_fire2(gowc::u8* p, gowc::u8* level, gowc::u8* c, gowc::u32 handle); }   // 0xc0148 (arrow_fire_b179.cpp: event 4)

namespace gowc::engine {
f32 anim_player_time2(void* anim);                                                           // 0x20f250 (class3_track2.cpp)
f32 anim_player_length2(void* anim);                                                         // 0x20ea10 (class3_track2.cpp)
u32 anim_play_clip2(f32 blend, Obj* anim, u32 clip, be<u32>* out, u32 max, s32 a, s32 b);    // 0x20f384 (model2.cpp)
Instance* instance_from_name2(const char* name);                                             // 0x24ee58 (instance2.cpp)
void model_alloc_world_joints2(Model* m);                                                    // 0x257a44 (model2.cpp)
}  // namespace gowc::engine

namespace gowc::assets {
u8 report_ignored();   // 0x118534 (gow1/assets/debug_report.cpp: always 1)
}  // namespace gowc::assets

namespace gowc::game {
void medusa_head_flash_c11();                     // 0x11b714 (medusa_c11.cpp)
void medusa_head_beam_c11();                      // 0x11be54 (medusa_c11.cpp)
void parts_reset_pose2(u8* o);                    // 0x13ec74 (script_objects2.cpp)
u8 hero_item_byte2(u32 item);                     // 0x89a50 (hero_stats2.cpp)
void magic_spend2(u8* p, f32 v);                  // 0x8cc6c (hero_stats2.cpp)
engine::WorldLevel* level_medusa2();              // 0x1186a4 (hero_stats2.cpp)
void medusa_beam_cones2(u8* c);                   // 0x11906c (earth_scripts2.cpp)
void hermes_holder_hang_b2(u8* h);                // 0x112748 (hermes2.cpp)
void hermes_holder_hang_a2(u8* h);                // 0x11323c (hermes2.cpp)
void hermes_holder_drop_a2(u8* h);                // 0x113184 (hermes2.cpp)
engine::Mat4* hermes_holder_joint2(u8* h);        // 0x1132f4 (hermes2.cpp)
void attachment_drop_c9(u8* a);                   // 0x112680 (name_finds_c9.cpp)
void stamp_value_b173(u8* o, u32 v);              // 0x89e50 (vslots_b173.cpp)
void medusa_hold_release_c9(u8* o);               // 0x118b9c (medusa_c9.cpp)
engine::WorldLevel* level_sub_weapon_olympus2();  // 0x11e61c (hero_stats2.cpp)

namespace {
be<u32>& w(void* base, u32 off) { return *reinterpret_cast<be<u32>*>(static_cast<u8*>(base) + off); }
be<f32>& f(void* base, u32 off) { return *reinterpret_cast<be<f32>*>(static_cast<u8*>(base) + off); }
u8* p8(u32 a) { return ptr<u8>(a); }

// the object of the command's handle (+0x64; null: a flagged or stale handle)
u8* command_obj(u8* o) {
    const u32 h = w(o, 0x64);
    if (h & 0xe0000000u) return nullptr;
    u8* e = p8(u32(g_00577518) + 8 + (h & 0x1ff) * 12);
    return u32(w(e, 0)) == h ? p8(w(e, 8)) : nullptr;
}
// the Medusa magic's GBL row (+0xe8, 0x4c bytes by hero item 0x10); a zero table word gives the row's offset alone
u8* medusa_row() {
    const u32 lv = hero_item_byte2(0x10);
    u8* t = p8(u32(g_00576790)) + 0xe8;
    const u32 v = w(t, 0);
    const u32 base = v ? addr_of(t) + u32(s32(v) >> 12) : 0u;
    return p8(base + lv * 0x4c);
}
// fctiwz: toward zero, saturating (NaN gives the most negative)
s32 fctiwz(f32 v) {
    if (!(v > -2147483648.0f)) return INT32_MIN;
    if (v >= 2147483648.0f) return INT32_MAX;
    return s32(v);
}
}  // namespace

// @gow2 0013ed9c @gow2 0013eddc  (identical; GOW1 rope::anim_random_clip_reset 0x809c0) SCR_AresSky's state: the
// object's parts at rest, the time -1 and no clip
void anim_random_clip_reset_c10(u32 state, engine::C4Obj* o) {
    u8* st = p8(state);
    parts_reset_pose2(reinterpret_cast<u8*>(o));
    f(st, 0) = -1.0f;
    w(st, 4) = 0xffffffffu;
}

// @gow2 0013ea74  (GOW1 rope::anim_random_clip 0x8065c) SCR_AresSky's frame: the instance's (+0x18) animation player
// (class 3); when it played to its end or went back in time, another clip than the last (at random among the def's
// +0x14 clips, when there are more than one) is played; the time kept
void anim_random_clip_c10(u32 state, engine::C4Obj* co) {
    u8* st = p8(state);
    u8* o = reinterpret_cast<u8*>(co);
    u8* in = p8(w(o, 0x18));
    const u32 link = w(in + s32(u32(g_007eec74[3])) * 4 + 0xb0, 8);
    if (!link || !(link - 0x14)) return;
    u8* anim = p8(link - 0x14);
    const f32 t = engine::anim_player_time2(anim);
    const f32 len = engine::anim_player_length2(anim);
    if (t >= len || f32(f(st, 0)) > t) {
        const u32 n = w(p8(w(anim, 0x1c)), 0x14);
        if (n > 1) {
            s32 c;
            do {
                c = engine::rng_below(&engine::g_rng, n);
            } while (s32(u32(w(st, 4))) == c);
            w(st, 4) = u32(c);
            engine::anim_play_clip2(-1.0f, reinterpret_cast<engine::Obj*>(anim), u32(c), nullptr, 0, 1, 0);
        }
    }
    f(st, 0) = t;
}

// @gow2 00119e3c  SCR_MedusaHeadBomb's run (one shot: +0x2a -1): the bomb's magic spent (the row's +0x34) and the
// row's event (+0x30, self-relative) run as a move event 4 in the Medusa level on the command's creature, toward
// its target (hit volumes +0x48). NB a stale handle: the PS3 reads the target through null; the PC skips the event.
void scr_medusa_head_bomb_c10(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    u8* c = command_obj(o);
    u8* row = medusa_row();
    magic_spend2(p8(u32(g_00577968)), f(row, 0x34));
    u8* at = row + 0x30;
    const u32 v = w(at, 0);
    const u32 ev = v + addr_of(at);
    if (v && ev && c) {
        u8* lvl = reinterpret_cast<u8*>(level_medusa2());
        arrow_event_fire2(p8(ev), lvl, c, w(p8(w(c, 0x1c0)), 0x48));
    }
    *reinterpret_cast<be<s16>*>(o + 0x2a) = s16(-1);
}

// @gow2 0011bd48  SCR_MedusaHeadFlash's run (one shot: +0x2a -1): the Medusa level's object told (slot 0x40), the
// beam's cones set (0x11906c), the flash (0x11b714), class 22's slot 0x44
void scr_medusa_head_flash_c10(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    u8* c = command_obj(o);
    if (assets::report_ignored()) {
        auto* hd = ptr<engine::ObjHdr>(addr_of(level_medusa2()) + 4);
        engine::ObjClass* lc = engine::obj_class_of(hd);
        lc->vt->slot_40(lc, hd);
        medusa_beam_cones2(c);
        medusa_head_flash_c11();
        engine::ObjClass* c22 = engine::class_by_type(22);
        c22->vt->slot_44(c22);
    }
    *reinterpret_cast<be<s16>*>(o + 0x2a) = s16(-1);
}

// @gow2 00112800 @gow2 001135b0  (identical) SCR_HermesBeam's state (0x18 bytes) for record `rec`: +0 the object's instance (+0x18), +4 / +8 the
// instances named at the record's +0x18 / +0x30, +0xc the record, +0x10 the object's joint (+0x2e), +0x14 bits (1:
// the record's +0x48 is set); the second instance hung (0x112748); the state is put at the tail of the beam holders'
// list (the time bar's +8, a node from pool 0x7efb84), the instance's model gets its world joints, and a kind-4
// handle for the state is made
void hermes_beam_state_c10(u32 state, engine::C4Obj* co, u32 rec) {
    u8* st = p8(state);
    u8* o = reinterpret_cast<u8*>(co);
    u8* r = p8(rec);
    w(st, 0) = u32(w(o, 0x18));
    w(st, 4) = addr_of(engine::instance_from_name2(reinterpret_cast<const char*>(r + 0x18)));
    w(st, 8) = addr_of(engine::instance_from_name2(reinterpret_cast<const char*>(r + 0x30)));
    w(st, 0xc) = rec;
    w(st, 0x10) = u32(u16(*reinterpret_cast<be<u16>*>(o + 0x2e)));
    w(st, 0x14) = 0u;
    hermes_holder_hang_b2(st);
    if (w(p8(w(st, 0xc)), 0x48)) w(st, 0x14) = u32(w(st, 0x14)) | 1u;
    // 0x7efb84 is the boot heap layout's node pool (g_heaps.pool_12), not a word of its own: the port once read an
    // unset placeholder here, so the first beam on the Sisters of Fate island crashed (issue #98)
    u8* n = static_cast<u8*>(mem::pool_alloc(mem::g_heaps.pool_12.get()));
    u8* list = g_0058da44;
    w(n, 4) = 0u;
    w(n, 8) = state;
    const u32 tail = w(list, 0xc);
    w(n, 0) = addr_of(list + 8);
    w(list, 0xc) = addr_of(n);
    w(n, 4) = tail;
    w(p8(tail), 0) = addr_of(n);
    engine::model_alloc_world_joints2(ptr<engine::Model>(u32(w(p8(w(st, 0)), 0xfc))));
    be<u32> h;
    engine::obj_handle_create(&h, ptr<engine::HandleTable>(u32(g_00577518)), ptr<engine::Instance>(u32(w(st, 0))), st, 4);
}


// @gow2 00113360  SCR_HermesBeam's frame: with the record's beam (+0x14 bit 0) the first instance hangs (0x11323c),
// else it is taken off (0x113184). While the hero state has flag 0x400, a clear line (category 0xfe14e008, mask
// 0x4d330040, flags 2) from the holder's joint to the player's aim point (slot 32, 1) hangs the second instance
// (0x112748) and gives the player (0x89e50) the instance's first 0x80000000-tagged handle (0: none); otherwise the
// attachment's child is dropped (0x112680)
void hermes_beam_frame_c10(u32 state, engine::C4Obj*) {
    u8* st = p8(state);
    if (!(u32(w(st, 0x14)) & 1)) {
        hermes_holder_drop_a2(st);
        attachment_drop_c9(st);
        return;
    }
    hermes_holder_hang_a2(st);
    u8* pl = p8(u32(g_00577968));
    if (!pl || !(u32(w(g_005775b8, 0x54)) & 0x400)) {
        attachment_drop_c9(st);
        return;
    }
    const engine::Mat4* jm = hermes_holder_joint2(st);
    const engine::Vec4 from{jm->m[12], jm->m[13], jm->m[14], jm->m[15]};
    u8* hero = p8(w(pl, 4));
    alignas(16) engine::Vec4 aim;
    void* const* vt = reinterpret_cast<bep<void* const>*>(hero)->get();
    reinterpret_cast<void (*)(engine::Vec4*, void*, u32)>(vt[32])(&aim, hero, 1u);
    CollQuery2& q = coll_query2();
    q._00 = 0xfe14e008u;
    q._20 = 0u;
    q.mask = 0x4d330040u;
    q.flags = 2u;
    q.report = nullptr;
    q._10[0] = 0u;
    q._10[1] = 0u;
    q._10[2] = 0u;
    q.data = 0u;
    if (level_hit_segment2(u32(g_006b9ce8), from, aim)) {
        attachment_drop_c9(st);
        return;
    }
    hermes_holder_hang_b2(st);
    u32 h = 0;
    if (const u32 ring = w(p8(w(st, 0)), 0xf4)) {
        for (u32 n = w(p8(ring), 0); n != ring; n = w(p8(n), 0)) {
            if ((u32(w(p8(n), 8)) & 0xe0000000u) == 0x80000000u) {
                h = w(p8(n), 8);
                break;
            }
        }
    }
    stamp_value_b173(pl, h);
}


// @gow2 0011c8c0  SCR_MedusaHeadBeam's run: the Medusa level's object told (slot 0x40); the first frame (+0x2c
// 0x4000 set) its release is medusa_hold_release_c9 and it holds the magic (+0x24), the first holder setting the
// beam's cones on the command's creature; then the beam (0x11be54) and class 22's slot 0x44
void scr_medusa_head_beam_c10(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    if (!assets::report_ignored()) return;
    auto* hd = ptr<engine::ObjHdr>(addr_of(level_medusa2()) + 4);
    engine::ObjClass* lc = engine::obj_class_of(hd);
    lc->vt->slot_40(lc, hd);
    auto& f2c = *reinterpret_cast<be<u16>*>(o + 0x2c);
    if (!(u16(f2c) & 0x4000)) {
        f2c = u16(0x4000);
        *reinterpret_cast<bfn<void(u8*)>*>(o + 0x48) = medusa_hold_release_c9;
        const u32 n = u32(w(g_0058db78, 0x24)) + 1;
        w(g_0058db78, 0x24) = n;
        if (n == 1) medusa_beam_cones2(command_obj(o));
    }
    medusa_head_beam_c11();
    engine::ObjClass* c22 = engine::class_by_type(22);
    c22->vt->slot_44(c22);
}

// @gow2 0011e720  SCR_OlympusBolt's run (one shot: +0x2a -1): the event of the Olympus row (GBL +0xec, 0x28 bytes by
// hero item 0x11; its +4 table, self-relative words by the record's +0x10 float) run as a move event 4 in the
// sub-weapon level on the command's creature, toward its target (hit volumes +0x48). NB a stale handle: the PS3
// reads the target through null; the PC skips the event.
void scr_olympus_bolt_c10(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    u8* c = command_obj(o);
    const f32 which = f(p8(w(o, 0x6c)), 0x10);
    const u32 lv = hero_item_byte2(0x11);
    u8* t = p8(u32(g_00576790)) + 0xec;
    const u32 tv = w(t, 0);
    const u32 row = (tv ? addr_of(t) + u32(s32(tv) >> 12) : 0u) + lv * 0x28;
    u8* tab = p8(row + 4);
    const u32 v4 = w(tab, 0);
    const u32 list = v4 ? addr_of(tab) + u32(s32(v4) >> 12) : 0u;
    u8* at = p8(list + u32(fctiwz(which)) * 4);
    const u32 v = w(at, 0);
    const u32 ev = v + addr_of(at);
    if (v && ev && c) {
        u8* lvl = reinterpret_cast<u8*>(level_sub_weapon_olympus2());
        arrow_event_fire2(p8(ev), lvl, c, w(p8(w(c, 0x1c0)), 0x48));
    }
    *reinterpret_cast<be<s16>*>(o + 0x2a) = s16(-1);
}

}  // namespace gowc::game
