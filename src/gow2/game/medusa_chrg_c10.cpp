// SuperMedo God of War Collection PC - decompiled GOW2: SCR_MedusaHeadChrgEvts's run. Checked
// against the asm.
//
// The Medusa block g_0058db78: +0 the charge scripts running, +0x3c the charge time so far (in frames).
#include "gowc/types.h"
#include <bit>
#include <cmath>
#include "gow1/engine/c4_object.h"
#include "gow1/engine/object.h"

extern "C" {
extern gowc::be<gowc::u32> g_00577968;     // the player
extern gowc::be<gowc::u32> g_00576790;     // the "GBL_Global" block
extern gowc::be<gowc::f32> g_0056bafc[3];  // the time-scale groups' rates
extern gowc::be<gowc::f32> g_0056baf0;     // the frame step (60ths)
extern gowc::u8 g_0058db78[0x40];          // the Medusa magic's state
}

namespace gowc::game {
void anim_ctl_seek_all2(u8* ctl, u32 hash, f32 t);   // 0xcebe0 (hit_volume2.cpp)
u8 hero_item_byte2(u32 item);                                                             // 0x89a50 (hero_stats2.cpp)
u8* move_event_pick2(u8* m, s32 kind, u32 tgt, s32 tmove, s32 tcls, s32 thp, u32 want);   // 0xe6a78 (hit_volume2.cpp)
void move_queue2(f32 t, u8* m, u8* e);                                                    // 0xe3aa8 (hit_volume2.cpp)
s32 magic_affordable2(u8* p, f32 cost);                                                   // 0x8a270 (player_hud2.cpp)
void count_58db78_down_c7();                                                              // 0x11853c (vslots_c7.cpp)

namespace {
be<u32>& w(void* base, u32 off) { return *reinterpret_cast<be<u32>*>(static_cast<u8*>(base) + off); }
be<f32>& f(void* base, u32 off) { return *reinterpret_cast<be<f32>*>(static_cast<u8*>(base) + off); }
u8* p8(u32 a) { return ptr<u8>(a); }
u8* rel12(u8* at) {
    const u32 v = w(at, 0);
    return v ? at + (s32(v) >> 12) : nullptr;
}
f32 half(u16 h) {
    const u32 bits = (u32(h & 0x8000) << 16) | (u32(h & 0x7fff) << 13);
    return std::bit_cast<f32>(bits) / std::bit_cast<f32>(0x07800000u);
}
}  // namespace

// @gow2 00119f60  SCR_MedusaHeadChrgEvts's run. The first run marks the object (+0x2c = 0x4000), sets its release
// (one charge script fewer, 0x11853c) and counts it; the first of all restarts the charge time (+0x3c). Past the
// move's (+0x68) +4 track time +0xc the track's end (+0x3c's +0x14, else 0) the player's (+4) slot-13 object gets
// 0xcebe0 with the end times the Medusa row's (GBL +0xe8, 0x4c bytes by hero item 0x10) +0x44. The charge time
// grows by the frame; unless the player's +8 +4 +0x28 bit 5 is set the move picks event 0x1d (row +0x48 bit 1, the
// magic +0x40 affordable and the charge +0x3c reached) or 0x1c, and queues it with the ring's +5 / +6 reset, at 0
// for an event with flag 0x400, else at the event's half float +0x12.
void scr_medusa_head_chrg_evts_c10(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    auto& f2c = *reinterpret_cast<be<u16>*>(o + 0x2c);
    if (!(u16(f2c) & 0x4000)) {
        f2c = u16(0x4000);
        *reinterpret_cast<bfn<void()>*>(o + 0x48) = count_58db78_down_c7;
        const u32 n = u32(w(g_0058db78, 0)) + 1;
        w(g_0058db78, 0) = n;
        if (n == 1) w(g_0058db78, 0x3c) = 0u;
    }
    u8* pl = p8(u32(g_00577968));
    const u32 lv = hero_item_byte2(0x10);
    u8* row = rel12(p8(u32(g_00576790)) + 0xe8) + lv * 0x4c;
    u8* mv = p8(w(o, 0x68));
    u8* trk = p8(w(mv, 4));
    u8* arg = p8(w(p8(w(mv, 0x6c)), 8));
    f32 end = 0.0f;
    if (const u32 e = w(trk, 0x3c)) end = f(p8(e), 0x14);
    if (f32(f(trk, 0xc)) >= end) {
        u8* ctl = engine::vcall<u8*>(p8(w(pl, 4)), 13);
        anim_ctl_seek_all2(ctl, addr_of(arg), end * f32(f(row, 0x44)));
    }
    f(g_0058db78, 0x3c) = std::fmaf(f32(g_0056bafc[2]), f32(g_0056baf0), f32(f(g_0058db78, 0x3c)));
    if ((u32(w(p8(w(p8(w(pl, 8)), 4)), 0x28)) >> 5) & 1) return;
    s32 kind = 0x1c;
    if ((row[0x48] & 2) && magic_affordable2(pl, f(row, 0x40)) &&
        f32(f(row, 0x3c)) <= f32(f(g_0058db78, 0x3c)))
        kind = 0x1d;
    u8* m = p8(w(o, 0x68));
    u8* e = move_event_pick2(m, kind, 0, -1, -1, -1, 0);
    if (!e) return;
    m[0x2b8 + 6] = 0;
    m[0x2b8 + 5] = 0xff;
    const f32 t = (u32(w(e, 8)) & 0x400) ? 0.0f : half(*reinterpret_cast<be<u16>*>(e + 0x12));
    move_queue2(t, m, e);
}

}  // namespace gowc::game
