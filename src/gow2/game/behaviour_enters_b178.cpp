// SuperMedo God of War Collection PC - decompiled GOW2: behaviour enter slots: the beam totter's
// (table 0x512320) and the Pegasus's (table 0x512700). Checked against the asm.
#include "gowc/types.h"
#include <cstdio>
#include <cstdlib>
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/instance.h"
#include "gow1/engine/object.h"
#include "gow1/game/hfsm.h"

extern "C" {
extern gowc::be<gowc::u32> g_00577968;    // the player
extern gowc::u8 g_005775b8[0x3b4];        // the hero state (+0x87 the magic level kept)
}

namespace gowc::engine {
struct PushPullData;
PushPullData* push_pull_data(Hfsm* h);    // 0xf99b4 (listener_base.cpp)
}

namespace gowc::game {
u8* actor_make_body2(engine::Instance* in, u8* src);                 // 0x64574 (creature2.cpp)
void hero_magic_level_set2(u8* player, u32 level);                   // 0x89b34 (hero_stats2.cpp)
void peg_mount_c12(u8* so, u32 arg, s16 mode, s16 v, u32 hash);     // 0x12bcd0 (peg_screen_c12.cpp)

namespace {
template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }
be<u32>& w(void* base, u32 off) { return at<be<u32>>(base, off); }
u8* p8(u32 a) { return ptr<u8>(a); }
}  // namespace

// @gow2 000f7be8  the beam totter behaviour's enter: the owner's (the HFSM's +0x1c) level frame entry
// "SND_BEAM_TOTTER_LP" (+0x14); when there is one, a default class 26 body (8, 30, kind 1, on the owner) made on the
// owner (+0x10; 0 otherwise); +0x18 byte 0. The first state is at +0xc.
engine::HfsmState* beam_totter_enter_b178(engine::Behaviour* self, engine::Hfsm* h, engine::HfsmMsg*) {
    u8* b = reinterpret_cast<u8*>(self);
    u8* owner = p8(u32(w(h, 0x1c)));
    engine::ObjClass* c = engine::obj_class_by_index(1);
    u8* level = static_cast<u8*>(c->vt->slot_50(c, reinterpret_cast<engine::ObjHdr*>(owner)));
    const u32 snd = engine::level_find(p8(u32(w(level, 0x88))), "SND_BEAM_TOTTER_LP");
    w(b, 0x14) = snd;
    if (snd == 0) {
        w(b, 0x10) = 0u;
    } else {
        w(b, 0x10) = addr_of(actor_make_body2(reinterpret_cast<engine::Instance*>(owner), nullptr));
    }
    b[0x18] = 0;
    return reinterpret_cast<engine::HfsmState*>(b + 0xc);
}

// @gow2 000f9cf8  the Pegasus behaviour's enter (its actor at +4): the flight path state (the actor's +0x30c) cleared
// (+0x1fc 1, the rest 0), the screen object mounted from the definition's data (+4 the path, +8 the hit set, +0xc the
// mode); a riding mount (mode 0) keeps the magic byte (+0x6cc: taken when unset, 0xff, or when the data's +0x18 is
// 0xff), sets the hero's magic to the level kept (+0x87, at least 1) and the hero's creature +0x168 low half to
// 0x4000; another mode unsets +0x6cc. The first state is at +0x6e0.
engine::HfsmState* pegasus_enter_b178(engine::Behaviour* self, engine::Hfsm* h, engine::HfsmMsg*) {
    u8* b = reinterpret_cast<u8*>(self);
    u8* d = reinterpret_cast<u8*>(engine::push_pull_data(h));
    u8* ps = b + 0x310;
    w(ps, 0x200) = 0u;
    w(ps, 0x1f0) = 0u;
    for (u32 o = 0x238; o >= 0x204; o -= 4) w(ps, o) = 0u;
    w(ps, 0x1fc) = 1u;
    w(ps, 0x1cc) = 0u;
    for (u32 o = 0x1ec; o >= 0x1d0; o -= 4) w(ps, o) = 0u;
    u8* a = b + 4;
    if (std::getenv("GOWC_SPAWNLOG"))   // (PC test aid)
        std::fprintf(stderr, "pegasus: enter mode %d path %d\n", s32(s16(u16(at<be<u16>>(d, 0xc)))), s32(s16(u16(at<be<u16>>(d, 4)))));
    peg_mount_c12(a, addr_of(h) + 4, s16(u16(at<be<u16>>(d, 0xc))), s16(u16(at<be<u16>>(d, 4))), u32(w(d, 8)));
    if (u16(at<be<u16>>(d, 0xc)) != 0) {
        a[0x6cc] = 0xff;
        return reinterpret_cast<engine::HfsmState*>(b + 0x6e0);
    }
    if (a[0x6cc] == 0xff || d[0x18] == 0xff) a[0x6cc] = d[0x18];
    const u8 lv = g_005775b8[0x87];
    hero_magic_level_set2(p8(u32(g_00577968)), lv > 0 ? u32(lv) : 1u);
    u8* c = p8(u32(w(p8(u32(g_00577968)), 4)));
    w(c, 0x168) = (u32(w(c, 0x168)) & 0xffff0000u) | 0x4000u;
    return reinterpret_cast<engine::HfsmState*>(b + 0x6e0);
}

}  // namespace gowc::game
