// SuperMedo GoW Collection decomp: GOW2's Wind magic (Atlas Quake's companion: the Typhon's Bane bow) scripts,
// registered by 0x142ba4 in tmove2.cpp. Each checked against the asm.

#include <cstring>

#include "gow1/engine/c4_object.h"
#include "gow1/engine/model.h"
#include "gow1/engine/world_level.h"
#include "gow2/game/effect_handle2.h"
#include "gow1/engine/object.h"
#include "gow1/engine/name_hash.h"

extern "C" {
extern gowc::be<gowc::u32> g_00577518;   // the handle table
extern gowc::be<gowc::u32> g_00577968;   // the player
extern gowc::be<gowc::u32> g_00576790;   // the "GBL_Global" block
extern gowc::u8 g_0058de30[0x438];       // the Wind bow's state (+0 the charge-up instance)
extern gowc::be<gowc::f32> g_0058e268;   // the Wind bow's charge so far (0x58de30 +0x438)
extern gowc::be<gowc::u32> g_0058e26c;   // 1 while the bow is charging (+0x43c)
extern gowc::be<gowc::u32> g_0058e270;   // the charge's outcome: 1 full, 0 short (+0x440)
extern gowc::u8 g_0058e274;              // the trigger's queued shots (signed, at most 1; 0x58de30 +0x444)
extern gowc::be<gowc::u32> g_00576758;   // the "game paused" word
extern gowc::be<gowc::f32> g_0056bafc[];  // the time-scale groups' rates
extern gowc::be<gowc::f32> g_0056baf0;    // the frame step (60ths)
}

namespace gowc::engine {
void anim_player_clip_rate2(f32 rate, Obj* anim, u32 idx);   // 0x20e3ec (anim_clip_evals2.cpp)
Instance* instance_from_name2(const char* name);           // 0x24ee58 (instance2.cpp)
void instance_detach2(Instance* in, Instance* child, u32 keep);   // 0x24d574 (instance_put2.cpp)
void instance_attach2(Instance* in, Instance* child, s32 joint);  // 0x24caa0 (instance2.cpp)
void instance_set_time_group2(Instance* in, s16 group);    // 0x24c484
void instance_def_release2(Instance* in);                  // 0x24ea98 (instance_put2.cpp)
Instance* instance_from_def2(const ObjDef* def);           // 0x24ec34 (instance2.cpp)
f32 class3_eval_dt2(u8* e);                                // 0x2267d0 (class3_track2.cpp)
s32 instance_cache_free_named2(const char* name);          // 0x24dd14 (instance2.cpp)
}  // namespace gowc::engine

namespace gowc::orb {
void fx_handle_construct_named_at2(FxHandle2* h, const char* name, u32 flags, engine::Mat4 m, engine::Instance* parent,
                                   s32 joint);   // 0xc7ad4 (effect_handle2.cpp)
}  // namespace gowc::orb

namespace gowc::game {
u8 hero_item_byte2(u32 item);               // 0x89a50 (hero_stats2.cpp)
engine::WorldLevel* level_wind2();          // 0x142d70 (hero_stats2.cpp)
u32 cutscene_objs_live2();                  // 0x142a54 (hero_stats2.cpp)
u8* move_event_pick2(u8* m, s32 kind, u32 tgt, s32 tmove, s32 tcls, s32 thp, u32 want);   // 0xe6a78 (hit_volume2.cpp)
void move_queue2(f32 t, u8* m, u8* e);      // 0xe3aa8 (hit_volume2.cpp)
s32 magic_affordable2(u8* p, f32 cost);     // 0x8a270 (player_hud2.cpp)

namespace {
template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }
u32 w(void* base, u32 off) { return at<be<u32>>(base, off); }
u8* p8(u32 a) { return ptr<u8>(a); }
u8* handle_obj(u32 h) {
    if (h & 0xe0000000u) return nullptr;
    u8* e = p8(u32(g_00577518) + 8 + (h & 0x1ff) * 12);
    return w(e, 0) == h ? p8(w(e, 8)) : nullptr;
}
}  // namespace

// @gow2 001444b8  SCR_WindGustPlayback run: the creature's (+0x64) animation player (slot 13 -> +0x90) plays the
// script's clip (+0x68 -> +4 -> +0x3c -> +0x1e) at the rate of the Wind magic's level row (GBL +0x114, packed link,
// 0xb8 a row by hero item 3; GBL +0x118 itself while the player creature's +0x168 has 0x4000) +0xc; one shot
void scr_wind_gust_playback2(engine::C4Obj* co) {
    u8* s = reinterpret_cast<u8*>(co);
    u8* o = handle_obj(w(s, 0x64));
    if (!o) return;   // (the PS3 goes on with a null object)
    u8* ctl = engine::vcall<u8*>(o, 13);
    u8* row;
    if (w(p8(w(p8(u32(g_00577968)), 4)), 0x168) & 0x4000) {
        row = p8(u32(g_00576790)) + 0x118;
    } else {
        const u32 lv = hero_item_byte2(3);
        u8* l = p8(u32(g_00576790)) + 0x114;
        const u32 v = w(l, 0);
        row = (v ? l + (s32(v) >> 12) : nullptr) + lv * 0xb8;
    }
    u8* clip = p8(w(p8(w(p8(w(s, 0x68)), 4)), 0x3c));
    engine::anim_player_clip_rate2(at<be<f32>>(row, 0xc), ptr<engine::Obj>(w(ctl, 0x90)), at<be<u16>>(clip, 0x1e));
    at<be<u16>>(s, 0x2a) = 0xffff;
}

// @gow2 001432b0  SCR_WindBlowHit run: in the "WAD_R_M_Wind" level, the effect "goWindBlowHit" at the player's synch
// joint (its control's +0xec) when there is a player; one shot
void scr_wind_blow_hit2(engine::C4Obj* co) {
    u8* lvl = reinterpret_cast<u8*>(level_wind2());
    engine::ObjClass* lc = engine::obj_class_by_index(u16(w(lvl, 4)));
    lc->vt->slot_40(lc, reinterpret_cast<engine::ObjHdr*>(lvl + 4));
    engine::ObjClass* c22 = engine::class_by_type(22);
    if (u32(g_00577968)) {
        u8* hero = p8(w(p8(u32(g_00577968)), 4));
        engine::Model* model = ptr<engine::Instance>(w(hero, 4))->model.get();
        u8* ctl = engine::vcall<u8*>(hero, 13);
        const s32 joint = s16(at<be<u16>>(ctl, 0xec));
        if (u64(model->stamp) != u64(engine::g_xform_stamp)) engine::model_update(model, engine::g_xform_stamp);
        engine::Mat4 m;
        std::memcpy(&m, &model->world_joints.get()[joint], sizeof m);
        orb::FxHandle2* fx = orb::fx_handle_alloc2(p8(c22->vt->slot_48(c22)));
        if (fx) orb::fx_handle_construct_named_at2(fx, "goWindBlowHit", 0, m, nullptr, -1);   // (no check on the PS3)
    }
    at<be<u16>>(reinterpret_cast<u8*>(co), 0x2a) = 0xffff;
    c22->vt->slot_44(c22);
}

// ---- the Wind bow held in the hand (0x58de30: +0 the "goWindGustChargeUp" instance, +0x434 set: none to make)
s32 model_find_joint2(engine::Model* m, u32 hash);   // 0x256c6c (creature2.cpp)

// @gow2 00143088  the creature's weapon joint: "LWEAPIH" (left) or "RWEAPIH" in its instance's model. Checked
// against the asm.
s32 wind_weapon_joint2(u8* c, u32 left) {
    auto* m = ptr<engine::Model>(w(p8(w(c, 4)), 0xfc));
    return model_find_joint2(m, engine::name_hash(left ? "LWEAPIH" : "RWEAPIH", 0));
}

// @gow2 00143118  the instance hung from the creature's weapon joint (wind_weapon_joint2): unless already on it,
// taken off its parent (+0x18) when it hangs from a joint (+0x60 not -1), then attached to the creature's
// instance there. Checked against the asm.
void wind_hold_in_hand2(u8* c, engine::Instance* in, u32 left) {
    u8* node = p8(w(c, 4));
    const s32 j = wind_weapon_joint2(c, left);
    const s32 now = s16(u16(at<be<u16>>(in, 0x60)));
    if (now == j) return;
    if (now != -1) engine::instance_detach2(ptr<engine::Instance>(w(in, 0x18)), in, 0);
    engine::instance_attach2(reinterpret_cast<engine::Instance*>(node), in, j);
}

// @gow2 001431b0  the charge-up instance made (unless 0x58de30 +0x434 says not): in the Wind's level,
// "goWindGustChargeUp" found, kept at 0x58de30, put in time group 2 and handed to its class's slot 0x20 (deactivate); then class
// 22's slot 0x44. Checked against the asm.
void wind_charge_up_make2() {
    if (w(g_0058de30, 0x434) != 0) return;
    u8* lvl = reinterpret_cast<u8*>(level_wind2());
    engine::ObjClass* lc = engine::obj_class_by_index(u16(at<be<u16>>(lvl, 6)));
    lc->vt->slot_40(lc, reinterpret_cast<engine::ObjHdr*>(lvl + 4));
    engine::Instance* in = engine::instance_from_name2("goWindGustChargeUp");
    at<be<u32>>(g_0058de30, 0) = addr_of(in);
    engine::instance_set_time_group2(in, 2);
    engine::Instance* got = ptr<engine::Instance>(w(g_0058de30, 0));
    engine::ObjClass* ic = engine::obj_class_by_index(u16(at<be<u16>>(got, 2)));
    ic->vt->deactivate(ic, reinterpret_cast<engine::ObjHdr*>(got));
    engine::ObjClass* c22 = engine::obj_class_by_index(22);
    c22->vt->slot_44(c22);
}

// @gow2 00142e6c  an instance taken off its parent (+0x18), then handed to its class's slot 0x20 (deactivate)
// when its +4 flags have 4. Checked against the asm.
void wind_instance_put_away2(engine::Instance* in) {
    u8* p = reinterpret_cast<u8*>(in);
    if (const u32 par = w(p, 0x18)) engine::instance_detach2(ptr<engine::Instance>(par), in, 0);
    if (u32(at<be<u16>>(p, 4)) & 4u) {
        engine::ObjClass* c = engine::obj_class_by_index(u16(at<be<u16>>(p, 2)));
        c->vt->deactivate(c, reinterpret_cast<engine::ObjHdr*>(p));
    }
}

// @gow2 00142f14  one user of the charge-up less (0x58de30 +0x431, a signed byte); at none the charge-up instance
// (+0) is put away when there is one. Checked against the asm.
void wind_charge_up_release2() {
    const s8 n = s8(g_0058de30[0x431] - 1);
    g_0058de30[0x431] = u8(n);
    if (n != 0) return;
    if (const u32 in = w(g_0058de30, 0)) wind_instance_put_away2(ptr<engine::Instance>(in));
}

// the Wind magic's level row (GBL +0x114, a packed link, 0xb8 a row by hero item 3), or GBL +0x118 itself while the
// player creature's +0x168 has 0x4000 (as in scr_wind_gust_playback2)
namespace {
u8* wind_level_row() {
    if (w(p8(w(p8(u32(g_00577968)), 4)), 0x168) & 0x4000) return p8(u32(g_00576790)) + 0x118;
    const u32 lv = hero_item_byte2(3);
    u8* l = p8(u32(g_00576790)) + 0x114;
    const u32 v = w(l, 0);
    return (v ? l + (s32(v) >> 12) : nullptr) + lv * 0xb8;
}
void class_slot(u8* in, u32 activate) {   // the instance's class (+2) slot 0x18 (activate) or 0x20 (deactivate)
    engine::ObjClass* c = engine::obj_class_by_index(u16(at<be<u16>>(in, 2)));
    if (activate) c->vt->activate(c, reinterpret_cast<engine::ObjHdr*>(in));
    else c->vt->deactivate(c, reinterpret_cast<engine::ObjHdr*>(in));
}
void scr_wind_charge_release2(u8*) { wind_charge_up_release2(); }   // (0x142f14 takes no object)
}  // namespace

// @gow2 001440fc  SCR_WindCharge run, only while the charge-up objects live (cutscene_objs_live2). First run: +0x2c
// set to 0x4000, the release (+0x48) 0x142f14, one more user of the charge-up (0x58de30 +0x431); the first user
// zeroes the charge (+0x438), brings the Wind's level in (its class's slot 0x40), makes the charge-up instance anew
// from its definition (time group 2, class 22's slot 0x44), hangs it in the creature's (+0x64 handle) right hand and
// deactivates it if it is active. Then each frame (not while paused, and only while +0x43c is 1): with the level
// row's +0xb6 bit 0 the charge grows by the frame step at time-scale group 2, the charge-up instance shown once it
// passes the row's +0x18; the script's evaluator (+0x68 -> +4) is held at its clip's length (+0x3c -> +0x14) times
// the row's +0x30, at most that length plus a step, once it got there; unless the player's +8 -> +4 -> +0x28 has
// 0x80, +0x440 = the charge reached the row's +0x18, and the script is done. Checked against the asm.
void scr_wind_charge2(engine::C4Obj* co) {
    u8* s = reinterpret_cast<u8*>(co);
    if (!cutscene_objs_live2()) return;
    u8* obj = handle_obj(w(s, 0x64));
    if (!(u32(at<be<u16>>(s, 0x2c)) & 0x4000)) {
        at<be<u16>>(s, 0x2c) = 0x4000;
        *reinterpret_cast<bfn<void(u8*)>*>(s + 0x48) = scr_wind_charge_release2;
        const s8 n = s8(g_0058de30[0x431] + 1);
        g_0058de30[0x431] = u8(n);
        if (n == 1) {
            *reinterpret_cast<be<u32>*>(&g_0058e268) = 0u;
            u8* lvl = reinterpret_cast<u8*>(level_wind2());
            engine::ObjClass* lc = engine::obj_class_by_index(u16(w(lvl, 4)));
            lc->vt->slot_40(lc, reinterpret_cast<engine::ObjHdr*>(lvl + 4));
            auto* old = ptr<engine::Instance>(w(g_0058de30, 0));
            const u32 def = w(old, 0x1c);
            engine::instance_def_release2(old);
            engine::Instance* in = engine::instance_from_def2(ptr<engine::ObjDef>(def));
            at<be<u32>>(g_0058de30, 0) = addr_of(in);
            engine::instance_set_time_group2(in, 2);
            engine::ObjClass* c22 = engine::obj_class_by_index(22);
            c22->vt->slot_44(c22);
            wind_hold_in_hand2(obj, ptr<engine::Instance>(w(g_0058de30, 0)), 0);
            u8* got = p8(w(g_0058de30, 0));
            if (u32(at<be<u16>>(got, 4)) & 4u) class_slot(got, 0);
        }
    }
    if (u32(g_00576758) != 0) return;
    u8* row = wind_level_row();
    if (u32(g_0058e26c) != 1) return;
    u8* hero = p8(u32(g_00577968));
    if (row[0xb6] & 1) {
        g_0058e268 = f32(g_0056bafc[2]) * f32(g_0056baf0) + f32(g_0058e268);
        if (f32(at<be<f32>>(row, 0x18)) < f32(g_0058e268)) {
            u8* in = p8(w(g_0058de30, 0));
            if (!(u32(at<be<u16>>(in, 4)) & 4u)) class_slot(in, 1);
        }
    }
    u8* e = p8(w(p8(w(s, 0x68)), 4));
    const u32 clip = w(e, 0x3c);
    const f32 len = clip ? f32(at<be<f32>>(p8(clip), 0x14)) : 0.0f;
    if (f32(at<be<f32>>(e, 0xc)) >= len) {
        f32 t = len * f32(at<be<f32>>(row, 0x30));
        const f32 cap = len + engine::class3_eval_dt2(e);
        if (!(t < cap)) t = cap;
        at<be<f32>>(e, 0xc) = t;
    }
    if (w(p8(w(p8(w(hero, 8)), 4)), 0x28) & 0x80) return;
    g_0058e270 = f32(at<be<f32>>(row, 0x18)) > f32(g_0058e268) ? 0u : 1u;
    at<be<u16>>(s, 0x2a) = 0xffff;
}

namespace {
// a half float as a float: its bits moved into place and scaled by 2^112 (0x07800000 is 2^-112)
f32 half_to_float(u16 h) {
    const u32 bits = ((u32(h) << 16) & 0x80000000u) | ((u32(h) << 13) & 0x0fffe000u);
    f32 v, scale;
    const u32 sb = 0x07800000u;
    std::memcpy(&v, &bits, 4);
    std::memcpy(&scale, &sb, 4);
    return v / scale;
}
// one more queued shot, kept at most 1 (a signed byte)
void shot_queue() {
    const s8 n = s8(g_0058e274 + 1);
    g_0058e274 = u8(n > 0 ? 1 : n);
}
// the release 0x142a94 (GOW1's thunderbolt_trigger_release, shared): one trigger user less (0x58de30 +0xc)
void scr_wind_trigger_release2(u8*) { g_0058de30[0xc] = u8(g_0058de30[0xc] - 1); }
}  // namespace

// @gow2 001445f8  SCR_WindTrigger run. First run: +0x2c = 0x4000, the release 0x142a94, one more trigger user
// (0x58de30 +0xc; the first one clears the state +0x43c and the queued shots +0x444). The charge-up instance is made
// (wind_charge_up_make2) unless +0x434 or the charge-up objects live. Not while paused, and only with the charge-up
// objects: with the state at most 1, button 0x80 held starts the charge (state 1, outcome +0x440 0) and, while the
// level row's +0xb6 bit 0 is clear, a press queues a shot; with bit 0 set a release does. Then the Wind's level is
// brought in (class slot 0x40); in state 0 or 2 "goWindTornado" (cached free instance, row bit 1, magic +0x50
// affordable) takes button 0x10: held = state 2, released = a shot; in any state but 1 or 2 "goWindTempest" (row bit
// 2, magic +0x88) takes button 0x20 likewise (state 3). After class 22's slot 0x44 the state picks the move event
// (1: 0x20 while 0x80 is held with row bit 0 set, else 0x1d with a full charge, 0x1c short; 2: 0x1e; 3: 0x1f); with a queued
// shot (or that held charge) the script's move (+0x68) gets its entry for that event, queued at its window's start
// (+0x12; 0 when its +8 has 0x400). Checked against the asm.
void scr_wind_trigger2(engine::C4Obj* co) {
    u8* s = reinterpret_cast<u8*>(co);
    if (!(u32(at<be<u16>>(s, 0x2c)) & 0x4000)) {
        at<be<u16>>(s, 0x2c) = 0x4000;
        *reinterpret_cast<bfn<void(u8*)>*>(s + 0x48) = scr_wind_trigger_release2;
        const s8 n = s8(g_0058de30[0xc] + 1);
        g_0058de30[0xc] = u8(n);
        if (n == 1) {
            g_0058e274 = 0;
            g_0058e26c = 0u;
        }
    }
    if (w(g_0058de30, 0x434) == 0 && !cutscene_objs_live2()) wind_charge_up_make2();
    if (u32(g_00576758) != 0) return;
    if (!cutscene_objs_live2()) return;
    u8* hero = p8(u32(g_00577968));
    u8* pad = p8(w(p8(w(hero, 8)), 4));
    u8* row = wind_level_row();
    auto cur = [&] { return w(pad, 0x28); };
    auto pressed = [&](u32 b) { return (cur() & ~w(pad, 0x2c) & b) != 0; };
    auto released = [&](u32 b) { const u32 c = cur(); return ((c ^ w(pad, 0x2c)) & ~c & b) != 0; };
    u32 fresh = 0;   // (r25) 0x80 held with row bit 0 set (the charge being held)
    if (u32(g_0058e26c) <= 1) {
        const u32 bit0 = row[0xb6] & 1;
        if (cur() & 0x80) {
            g_0058e26c = 1u;
            g_0058e270 = 0u;
            fresh = 1;
            if (bit0) {
                if (released(0x80)) shot_queue();
            } else if (pressed(0x80)) {
                fresh = 0;
                shot_queue();
            } else {
                fresh = 0;
            }
        } else if (bit0 && released(0x80)) {
            shot_queue();
        }
    }
    u8* lvl = reinterpret_cast<u8*>(level_wind2());
    engine::ObjClass* lc = engine::obj_class_by_index(u16(w(lvl, 4)));
    lc->vt->slot_40(lc, reinterpret_cast<engine::ObjHdr*>(lvl + 4));
    const u32 st = u32(g_0058e26c);
    if ((st == 0 || st == 2) && engine::instance_cache_free_named2("goWindTornado") && (row[0xb6] & 2) &&
        magic_affordable2(hero, at<be<f32>>(row, 0x50))) {
        if (cur() & 0x10) {
            g_0058e270 = 0u;
            g_0058e26c = 2u;
        }
        if (released(0x10)) shot_queue();
    }
    if (u32(g_0058e26c) - 1u > 1u && engine::instance_cache_free_named2("goWindTempest") && (row[0xb6] & 4) &&
        magic_affordable2(hero, at<be<f32>>(row, 0x88))) {
        if (cur() & 0x20) {
            g_0058e270 = 0u;
            g_0058e26c = 3u;
        }
        if (released(0x20)) shot_queue();
    }
    engine::ObjClass* c22 = engine::obj_class_by_index(22);
    c22->vt->slot_44(c22);
    s32 ev;
    switch (u32(g_0058e26c)) {
    case 2: ev = 0x1e; break;
    case 3: ev = 0x1f; break;
    case 1: ev = fresh ? 0x20 : (u32(g_0058e270) == 1 ? 0x1d : 0x1c); break;
    default: return;
    }
    if (g_0058e274 == 0 && !fresh) return;
    u8* m = p8(w(s, 0x68));
    u8* e = move_event_pick2(m, ev, 0, -1, -1, -1, 0);
    if (!e) return;
    m[0x2b8 + 6] = 0;
    m[0x2b8 + 5] = 0xff;
    const f32 t = (w(e, 8) & 0x400) ? 0.0f : half_to_float(at<be<u16>>(e, 0x12));
    move_queue2(t, m, e);
}

}  // namespace gowc::game
