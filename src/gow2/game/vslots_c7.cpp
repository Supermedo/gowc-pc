// SuperMedo God of War Collection PC - decompiled GOW2: small functions of the code from 0x100000 to 0x1fffff: GOW2 copies of GOW1 one-liners whose GOW1 files the gow2 target does not build (the GOW1 name is
// given), and setters / getters reached through tables (the data words that hold them, where who.py finds them).
#include "gowc/types.h"
#include "gow1/engine/c4_object.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/object.h"
#include "gow1/platform/trophy.h"

using namespace gowc;

extern "C" {
extern gowc::u8 g_0058d778[0x54];          // the lightning magic's state (+0x4c: kept by a cut scene)
extern gowc::be<gowc::u32> g_00577968;   // the player
extern gowc::be<gowc::u32> g_00577518;   // the object handle table (entries of 12 bytes from +8: handle, -, object)
extern gowc::be<gowc::u32> g_007eec6c;   // the script object being run (c4_level2.cpp)
extern gowc::u8 g_0058d7f4[0x24c];       // the Hammer sub-weapon (hero_stats2.cpp): +0x24 eight 0x48-byte slots, +0x244 its object
extern gowc::u8 g_0058db78[8];            // the Medusa magic's state (hero_stats2.cpp): +0 a count the 0x119f60 code raises
}

namespace gowc::game {

void viewports_set_far2(f32 far_plane);   // 0x10bf7c (game_flow2.cpp)
void lightning_end2();                    // 0x10ef50 (hero_stats2.cpp)

namespace {
u32 word(const void* p, u32 off) { return *reinterpret_cast<const be<u32>*>(static_cast<const u8*>(p) + off); }
void set_word(void* p, u32 off, u32 v) { *reinterpret_cast<be<u32>*>(static_cast<u8*>(p) + off) = v; }
}  // namespace

// ---- SCR_FarClip's state (GOW1 game/far_clip_b.cpp: the same 0xc bytes {object, far clip, applied}); the names
// are the GOW1 ones script_objects2.cpp calls

struct FarClip {
    bep<engine::C4Obj> obj;   // 0x00
    be<f32> far_clip;         // 0x04 from the data (in 16-unit steps)
    be<f32> applied;          // 0x08 the value last applied (-1 at first)
};
GOWC_SIZE(FarClip, 0xc);

// @gow2 0010bee0 @gow2 0010bef8  (GOW1 far_clip_construct 0x636d0 / 0x636e8; the two constructors)
void far_clip_construct(FarClip* f, engine::C4Obj* o, const u8* data) {
    f->obj = o;
    const f32 v = f32(*reinterpret_cast<const be<f32>*>(data));
    f->applied = -1.0f;
    f->far_clip = v;
}

// @gow2 0010bfe4  (GOW1 far_clip_apply 0x637d4) the far plane set (x16) when the value changed. Checked against the asm.
void far_clip_apply(FarClip* f) {
    if (f32(f->applied) == f32(f->far_clip)) return;
    viewports_set_far2(f32(f->far_clip) * 16.0f);
    f->applied = f32(f->far_clip);
}

// @gow2 0010ef94  (GOW1 raise_dead_keep 0xf6ea0, here the lightning magic's) a cut scene keeps the magic (+0x4c):
// keeping it ends it
void lightning_keep2(u32 keep) {
    set_word(g_0058d778, 0x4c, keep);
    if (keep) lightning_end2();
}

// ---- setters and getters

// @gow2 00100e90  (GOW1 signal_list_b.cpp 0x41e3f4's shape) the state's (+0x50) list (+0x1c) entries, past its
// 0xc-byte head (no references found)
u8* state_list_entries_c7(const u8* o) { return ptr<u8>(word(ptr<u8>(word(o, 0x50)), 0x1c) + 0xc); }

// @gow2 00114394  (table 0x512b10) a link dropped: the other side's +0x44 and this one's +0x14 cleared, its mode
// (+0x4d) 4
void link_drop_c7(u8* a, u8* b) {
    set_word(b, 0x44, 0);
    set_word(a, 0x14, 0);
    a[0x4d] = 4;
}

// @gow2 0011853c  (GOW1 medusa_head.cpp 0xec9e4's shape) the count at 0x58db78 lowered
void count_58db78_down_c7() { set_word(g_0058db78, 0, word(g_0058db78, 0) - 1); }

// @gow2 0011f428  (GOW1 game_set_savept_level 0x2c9b4's shape) the word at +0x1f4 set
void set_1f4_c7(u8* o, u32 v) { set_word(o, 0x1f4, v); }

// @gow2 00135d34  (table 0x512c88) the object at +0x129c hidden (state bits 0 and 1)
void hide_129c_c7(u8* o) {
    auto& st = *reinterpret_cast<be<u16>*>(ptr<u8>(word(o, 0x129c)) + 4);
    st = u16(u16(st) | 3);
}

// @gow2 001406ac @gow2 001406b8  (GOW1 stance_eval_begin 0xbb3e8's shape: a word, not a float) +0x10 cleared
// (0x1406b8 is called twice from 0x140d90; 0x1406ac has no references found)
void clear_10_c7(u8* o) { set_word(o, 0x10, 0); }

}  // namespace gowc::game

namespace gowc::engine {
void c26_obj_play2(void* emitter, u32 sound);   // 0x2a3f68 (c26_server2.cpp)
struct Instance;
void instance_def_release2(Instance* in);       // 0x24ea98 (instance_put2.cpp)
ObjClass* c4_obj_parent_level(ObjHdr* o);       // 0x24eed8 (instance_level.cpp)
}

namespace gowc::magic {

// @gow2 00119164  (GOW1 medusa_nuke_refused 0xedcc4; GOW2's creature keeps its sound object at +0x1a0) the "no magic"
// sound on the player: SND_IG_MAGICOUT found in the level of the player creature's instance (class 1's slot 0x50).
// Called by the shared src/gow1/magic/medusa_head.cpp. Checked against the asm.
void medusa_nuke_refused() {
    u8* creature = ptr<u8>(*ptr<be<u32>>(u32(g_00577968) + 4));
    engine::ObjClass* c = engine::obj_class_by_index(1);
    auto* level = static_cast<u8*>(c->vt->slot_50(c, ptr<engine::ObjHdr>(*ptr<be<u32>>(addr_of(creature) + 4))));
    const u32 snd = engine::level_find(ptr<u8>(*ptr<be<u32>>(addr_of(level) + 0x88)), "SND_IG_MAGICOUT");
    if (snd) engine::c26_obj_play2(ptr<void>(*ptr<be<u32>>(addr_of(creature) + 0x1a0)), snd);
}

}  // namespace gowc::magic

// ---- GOW2 copies with GOW2's offsets / flags

namespace gowc::game {

namespace {
// the object of a handle (the table entry's +8) when the entry still holds that handle; else null
u8* handle_obj_c7(u32 h) {
    const u8* e = ptr<u8>(u32(g_00577518) + (h & 0x1ff) * 12 + 8);
    if (word(e, 0) != h) return nullptr;
    return ptr<u8>(word(e, 8));
}
bool handle_live_c7(u32 h) {
    const u8* e = ptr<u8>(u32(g_00577518) + (h & 0x1ff) * 12 + 8);
    return word(e, 0) == h;
}
}  // namespace

// @gow2 00148a14  (GOW1 checkpoint_restart 0xb6aec's shape: here trophy 30 unlocked; reached from internal3_call2)
void trophy_30_unlock_c7() { platform::trophy_unlock(0x1e); }

// @gow2 0010a59c  (GOW1 creature_drop_spawned 0x81270, the slot at +0) a kept instance (+0) released and forgotten.
// Called from 0x10a5e4 and 0x10b7b0
void instance_slot_drop_c7(u8* slot) {
    if (!word(slot, 0)) return;
    engine::instance_def_release2(ptr<engine::Instance>(word(slot, 0)));
    set_word(slot, 0, 0);
}

// @gow2 00142aa8  (GOW1 camera_shake_active 0x510c0's shape) nonzero: the word at +0x20 is set
bool word20_set_c7(const u8* o) { return word(o, 0x20) != 0; }
// @gow2 00142b1c  (the same, the word at +0)
bool word0_set_c7(const u8* o) { return word(o, 0) != 0; }

// @gow2 00142c20  (GOW1 lightning_beam_free 0xea1ac, the test through 0x142b1c) the kept instance (+0) released and
// forgotten when set
void instance_slot_free_c7(u8* slot) {
    if (!word0_set_c7(slot)) return;
    engine::instance_def_release2(ptr<engine::Instance>(word(slot, 0)));
    set_word(slot, 0, 0);
}

// @gow2 00106fc4 @gow2 00107018  (GOW1 sub_track.cpp stop_effect 0xe8960; GOW2 sets bit 1, not bit 0) the effect
// (handle +0x14) told to end: its object's +4 |= 2. 0x107018 is called from 0x107098
void effect_end_c7(u8* s) {
    if (u8* obj = handle_obj_c7(word(s, 0x14))) set_word(obj, 4, word(obj, 4) | 2);
}

// @gow2 001185fc @gow2 00118ee0  (GOW1 eye_attack_stop_beam 0xecb50; GOW2 sets bit 1) the beam (handle +4) stopped,
// unless the running script object's level is being torn down (+8 bit 1). 0x1185fc is called from 0x118e00
void beam_stop_c7(u8* ea) {
    u8* beam = handle_obj_c7(word(ea, 4));
    if (!beam) return;
    auto* lvl = reinterpret_cast<u8*>(engine::c4_obj_parent_level(ptr<engine::ObjHdr>(u32(g_007eec6c))));
    if (u16(*reinterpret_cast<be<u16>*>(lvl + 8)) & 2) return;
    set_word(beam, 4, word(beam, 4) | 2);
}

// @gow2 001107d8  (GOW1 raise_dead_clear 0xf6d20, here the Hammer's: through TOC slot 0x53c434 from 0x11226c) the
// eight slots' instances (+0x24, 0x48 apart) released and forgotten, the Hammer's object (+0x244) forgotten
void hammer_clear_c7(engine::C4Obj*) {
    for (u32 off = 0x24; off != 0x264; off += 0x48) {
        if (const u32 in = word(g_0058d7f4, off)) engine::instance_def_release2(ptr<engine::Instance>(in));
        set_word(g_0058d7f4, off, 0);
    }
    set_word(g_0058d7f4, 0x244, 0);
}

void sub_track_frame_c10(u8* s, u8* c);   // 0x107754 (sub_track_c9.cpp)

// @gow2 00108074  (GOW1 sub_track_run 0xe9d24; GOW2: the creature handle at +0x64, the state at +0x50) one frame of
// the tracking: the state (when made) updated with the command's creature (a handle with a top-3-bit tag, or a
// stale one: null)
void sub_track_run_c7(u8* o) {
    const u32 h = word(o, 0x64);
    u8* c = nullptr;
    if (!(h & 0xe0000000u)) c = handle_obj_c7(h);
    if (const u32 st = word(o, 0x50)) sub_track_frame_c10(ptr<u8>(st), c);
}

}  // namespace gowc::game
