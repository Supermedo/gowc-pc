// SuperMedo God of War Collection PC - decompiled GOW2: SCR_SubTrack's rise (GOW1 sub_track_rise 0xe9298,
// src/gow1/foe/sub_track.cpp) with GOW2's actor fields. Not wired yet: GOW2's SCR_SubTrack run (0x1073dc) and its
// update are still open, so nothing calls this.
#include "gow1/engine/model_obj.h"
#include "gow1/engine/object.h"

extern "C" gowc::bep<void> g_00577518;   // the object handle table (GOW1 g_0053a6b4)

namespace gowc::game {

void actor_hit_volume_mark2(u8* a);   // 0x636bc (creature2.cpp)
void actor_wake_tree2(u8* a);         // 0x65eac (creature2.cpp)

namespace {
be<u32>& w(void* p, u32 off) { return *reinterpret_cast<be<u32>*>(static_cast<u8*>(p) + off); }
be<f32>& f(void* p, u32 off) { return *reinterpret_cast<be<f32>*>(static_cast<u8*>(p) + off); }

// the node's matrix: its local one (+0x20) without a joint (+0x60 -1), else its world one (+0x70), updated first
// when stale
const engine::Mat4* xform_of2(u8* in) {
    if (s16(*reinterpret_cast<be<u16>*>(in + 0x60)) == -1) return reinterpret_cast<const engine::Mat4*>(in + 0x20);
    if (u64(*reinterpret_cast<be<u64>*>(in + 0x68)) != u64(engine::g_xform_stamp))
        engine::node_update_world(reinterpret_cast<engine::WorldNode*>(in), engine::g_xform_stamp);
    return reinterpret_cast<const engine::Mat4*>(in + 0x70);
}
}  // namespace

// @gow2 0010750c  (GOW1 sub_track_rise 0xe9298; checked against the asm) the rise: the creature's transform is its
// instance's (orthonormalized; the hit volume marked, GOW1's actor_ctl_set_400), its +0x148 scale's z / w are 1
// (+0x158 0), +0x16c bit 0x100000 set, the instance tree woken; the effect (the run's +0x14 handle) told to stop
// (its +4 bit 2); +0x274 = 3
void sub_track_rise2(u8* s, u8* c) {
    u8* in = ptr<u8>(u32(w(c, 4)));
    engine::Mat4 m;
    engine::mat4_orthonormalize(&m, xform_of2(in));
    actor_hit_volume_mark2(c);
    for (int i = 0; i < 16; ++i) f(c, 0x50 + 4 * i) = f32(m.m[i]);
    w(c, 0x158) = 0u;
    f(c, 0x154) = 1.0f;
    f(c, 0x150) = 1.0f;
    w(c, 0x16c) = u32(w(c, 0x16c)) | 0x100000u;
    actor_wake_tree2(c);
    const u32 h = w(s, 0x14);
    u8* e = ptr<u8>(addr_of(g_00577518.get()) + (h & 0x1ff) * 12 + 8);
    if (u32(w(e, 0)) == h) {
        if (u8* obj = ptr<u8>(u32(w(e, 8)))) w(obj, 4) = u32(w(obj, 4)) | 2u;
    }
    w(c, 0x274) = 3u;
}

}  // namespace gowc::game
