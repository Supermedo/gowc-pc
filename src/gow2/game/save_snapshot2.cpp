// SuperMedo God of War Collection PC - decompiled GOW2: the save's snapshot (GOW1 save_snapshot_write 0xb69b0 and its
// pieces, src/gow1/game/game_start.cpp, player.cpp, hero_camera.cpp, behaviours.cpp). GOW2 keeps it inside the save
// stream's block (0x578810 +0x8830..+0x9100) and writes eight pieces:
//   +0x8830 the player (0xa0)        +0x88d0 the follow camera's blends (0x410)  +0x8ce0 the music (0xe4)
//   +0x8dc8 the script variables (0x1cc)  +0x8f98 the game flow block (0x98)     +0x9030 the play state (0x10)
//   +0x9040 the game's options (0x3c)     +0x9080 the kept statistics (0x80)
// and then keeps the seconds played in 0x581910.
#include <cstring>

#include "gow1/engine/object.h"
#include "gow1/engine/instance.h"
#include "gow1/mem/heap.h"
#include "gowc/arena.h"

extern "C" {
extern gowc::u8 g_00578810[];             // the save stream (the snapshot inside it)
extern gowc::be<gowc::u32> g_00581910;    // the seconds played when the snapshot was taken
extern gowc::u8 g_005775b8[];             // the hero state (0xa0 saved; +0x3b0 the player)
extern gowc::be<gowc::u32> g_00577968;    // the player
extern gowc::be<gowc::u32> g_00576790;    // the "GBL_Global" block (+4 / +8 the magic / rage maximum tables)
extern gowc::u8 g_00570588[];             // the faders and script variables (+0x14c..+0x318 saved)
extern gowc::u8 g_00577c30[];             // the game flow's block (+4..+0x9c saved; +0x79 a byte)
extern gowc::be<gowc::u32> g_005761f4;    // the game object
extern gowc::be<gowc::u32> g_0058b930;    // the music player (+4: the statistics, 22 words)
extern gowc::be<gowc::u16> g_005434a0;    // the difficulty
extern gowc::be<gowc::u32> g_0057675c, g_00576760, g_00576768, g_0057676c, g_00576770, g_00576774, g_00576778,
    g_0057677c, g_00576780, g_00576784, g_00576788, g_0057678c;   // play state words (GBL block 0x576758 +4..+0x34)
extern gowc::be<gowc::u32> g_cam_volumes_on2;   // 0x5434b8 (follow_cam2.cpp)
extern gowc::be<gowc::u32> g_00577e1c;    // set: a new game / level load (not a restart from a checkpoint)
extern gowc::be<gowc::u32> g_00577ea0;    // set: the difficulty is not taken from the save
extern gowc::be<gowc::u32> g_00576738;    // the level heap
extern gowc::be<gowc::u32> g_005761c8;    // (0x5753f8 +0xdd0)
// the script requests (0x570588 +0x4c0c..+0x4c30) and the kept level heap (+0x4c34)
extern gowc::be<gowc::u32> g_00575194, g_00575198, g_0057519c, g_005751a0, g_005751a4, g_005751a8, g_005751ac,
    g_005751b0, g_005751b4, g_005751b8, g_005751bc;
}

namespace gowc::orb {
void orbs_pending_points2(be<f32>* health, be<f32>* magic, be<f32>* rage, be<f32>* red);   // 0xc4148 (orb2.cpp)
}
namespace gowc::game {
struct FollowVols2;
void stream_write2(const void* src, u32 n);   // 0xca964 (save_stream2.cpp)
void player_state_restore2(const u8* src);   // 0x95224 (hero_stats2.cpp)
void follow_cam_reset2(u8* s, const u8* rec);   // 0x597ec (follow_cam2.cpp)
void music_restore2(const u8* snap);   // 0xcd57c (music2.cpp)
void controls_lock_set2(s32 which, s32 on);   // 0x4475c (follow_cam2.cpp)
void prompt_queue_show2(s32 id, f32 t, u32, s32 kind);   // 0xb40a4 (player_steps2.cpp)
void prompt_queue_held2(s32 id, s32 a, s32 b, s32 c);    // 0xb3ffc (game_flow2.cpp)
void prompt_queue_note2(s32 id, s32 kind);               // 0xb4054 (game_flow2.cpp)
void game_music_volume_set2(u8* g, s32 v);               // 0x33cd4 (game_object2.cpp)
void game_sound_volume_set2(u8* g, s32 v);               // 0x33c84 (game_object2.cpp)
void game_vibration_set2(u8* g, s32 v);                  // 0x33c08 (game_object2.cpp)
void game_widescreen_set2(u8* g, s32 on);                // 0x33ba0 (game_object2.cpp)
void game_sound_mode_set2(u8* g, s32 v);                 // 0x33b64 (game_object2.cpp)
}
extern "C" gowc::game::FollowVols2 g_follow_vols2;   // 0x576c6c (follow_cam2.cpp)

namespace gowc::game {

namespace {
template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }
be<u32>& w(void* base, u32 off) { return at<be<u32>>(base, off); }
be<f32>& f(void* base, u32 off) { return at<be<f32>>(base, off); }
u8* p8(u32 a) { return ptr<u8>(a); }

// GBL_Global's table at +off (its word: the self-relative offset << 12; 0: address 0, as on the PS3)
u8* gbl_table(u32 off) {
    u8* field = p8(u32(g_00576790) + off);
    const s32 o = s32(u32(w(field, 0)));
    return o ? field + (o >> 12) : nullptr;
}

// the statistics kept in a save (GOW2's statistics table 0x51049c: {kept, name} for each of the 22)
constexpr bool kStatKept[22] = {true,  true, false, false, true,  true,  true,  true, true, false, true,
                                true, false, false, false, true, true, true, true, true, true, true};

u8* snap(u32 off) { return g_00578810 + off; }
}  // namespace

// @gow2 00094f34  (GOW1 player_state_snapshot 0x79e54) the player for the save: the hero state (+0x58 cleared first)
// with the orbs still flying counted in (health to the creature's max +0x174, magic and rage to the GBL maximum of
// their level, red orbs to 999999), the creature's matrix (+0x10..+0x4f to +0x00), its flags +0x168 without 0x8400
// (+0x48) and +0x16c without 0xc (+0x4c)
void player_state_snapshot2(u8* dst) {
    u8* hs = g_005775b8;
    u8* c = p8(w(p8(u32(g_00577968)), 4));
    w(hs, 0x58) = 0u;
    u8 s[0xa0];
    std::memcpy(s, hs, 0xa0);   // @lib gow2 0036ade0 memcpy
    be<f32> health, magic, rage, red;
    orb::orbs_pending_points2(&health, &magic, &rage, &red);
    f32 h = f32(f(c, 0x170)) + f32(health);
    if (!(h < f32(f(c, 0x174)))) h = f(c, 0x174);
    f(s, 0x5c) = h;
    f32 m = f32(f(s, 0x60)) + f32(magic);
    const f32 mmax = f32(s16(at<be<u16>>(gbl_table(4), u32(hs[0x87]) * 2)));
    if (!(m < mmax)) m = mmax;
    f(s, 0x60) = m;
    f32 r = f32(f(s, 0x64)) + f32(rage);
    const f32 rmax = f32(s16(at<be<u16>>(gbl_table(8), u32(hs[0x88]) * 2)));
    if (!(r < rmax)) r = rmax;
    f(s, 0x64) = r;
    u32 orbs = u32(s64(f32(red))) + u32(w(s, 0x70));
    if (orbs > 999998u) orbs = 999999u;
    w(s, 0x70) = orbs;
    std::memcpy(s, c + 0x10, 0x40);
    w(s, 0x48) = u32(w(c, 0x168)) & 0xffff7bffu;
    w(s, 0x4c) = u32(w(c, 0x16c)) & ~0xcu;
    std::memmove(dst, s, 0xa0);   // @lib gow2 0036b3a4 memmove
}

// @gow2 0005de64  (GOW1 hero_cam_mode_snapshot 0x5d188 with the names) a camera mode for the save: its definition's
// name (+0x1c record +0x74, 0x17 chars) at +0, the name of the level its instance lives in at +0x18, its settings
// (+0x90..+0xcf) at +0x30 and +0x54 at +0x70
void cam_mode_snapshot2(u8* mode, u8* dst) {
    u8* def = p8(w(mode, 0x4c));
    engine::ObjClass* c1 = engine::obj_class_by_index(engine::kClassInstance);
    auto* lvl = static_cast<u8*>(c1->vt->slot_50(c1, ptr<engine::ObjHdr>(u32(w(def, 0x18)))));
    char name[0x18];
    std::strncpy(name, reinterpret_cast<const char*>(p8(w(p8(w(lvl, 0x88)), 0x34)) + 0x34), 0x18);   // @lib gow2 00372eec strncpy
    name[0x17] = 0;
    std::memcpy(dst + 0x18, name, 0x18);
    std::strncpy(name, reinterpret_cast<const char*>(p8(w(def, 0x1c)) + 0x74), 0x18);
    name[0x17] = 0;
    std::memcpy(dst, name, 0x18);
    std::memcpy(dst + 0x30, mode + 0x90, 0x40);
    f(dst, 0x70) = f32(f(mode, 0x54));
}

// @gow2 00056cc8  (GOW1 hero_cam_snapshot 0x51f94) the follow camera for the save: the volumes switch (0x5434b8) at
// +0, the count at +4 and each blend of its list (+0xa4, next +0) from +0x10, 0x80 a blend: its mode (+0x14) and its
// weight (+0xc at +0x74)
void follow_cam_snapshot2(u8* dst) {
    w(dst, 4) = 0u;
    w(dst, 0) = u32(g_cam_volumes_on2);
    u8* st = p8(w(reinterpret_cast<u8*>(&g_follow_vols2), 0));
    for (u32 b = w(st, 0xa4); b; b = w(p8(b), 0)) {
        const u32 n = w(dst, 4);
        w(dst, 4) = n + 1;
        u8* e = dst + 0x10 + n * 0x80;
        cam_mode_snapshot2(p8(w(p8(b), 0x14)), e);
        f(e, 0x74) = f32(f(p8(b), 0xc));
    }
}

// @gow2 000cb630  (GOW1 music_channel_snapshot 0xb847c) a music channel for the save: +0x3c..+0x53 to +0, +0x0c..+0x3b
// to +0x18, +0..+7 to +0x48, the byte +0x54 to +0x50; a channel that is off (+0x55 clear) saves zeros (its +0 byte
// and +0x18..+0x47, +0x48, +0x4c, +0x50)
void music_channel_snapshot2(const u8* c, u8* dst) {
    if (c[0x55] == 0) {
        dst[0] = 0;
        for (u32 o = 0x18; o < 0x48; o += 4) f(dst, o) = 0.0f;
        dst[0x50] = 0;
        w(dst, 0x48) = 0u;
        w(dst, 0x4c) = 0u;
        return;
    }
    std::memcpy(dst, c + 0x3c, 0x18);
    std::memcpy(dst + 0x18, c + 0x0c, 0x30);
    std::memcpy(dst + 0x48, c, 8);
    dst[0x50] = c[0x54];
}

// @gow2 000cb724  (GOW1 music_player_snapshot 0xb850c) the music player for the save (0xe4 bytes)
void music_player_snapshot2(const u8* p, u8* dst) {
    std::memcpy(dst + 0xa8, p + 0xd8, 4);
    music_channel_snapshot2(p, dst);
    music_channel_snapshot2(p + 0x6c, dst + 0x54);
    std::memcpy(dst + 0xac, p + 0xdc, 0x10);
    std::memcpy(dst + 0xbc, p + 0xf0, 0x28);
}

// @gow2 000cb800  (GOW1 music_snapshot 0xb85f8) the music for the save
void music_snapshot2(u8* dst) { music_player_snapshot2(p8(u32(g_0058b930)), dst); }

// @gow2 00018894  (GOW1 script_state_snapshot 0x191e0) the script variables (+0x14c..+0x317) copied out
void script_state_snapshot2(u8* dst) { std::memmove(dst, g_00570588 + 0x14c, 0x1cc); }

// @gow2 000b4a6c  the game flow block's +4..+0x9b copied out
void flow_state_snapshot2(u8* dst) { std::memmove(dst, g_00577c30 + 4, 0x98); }

// @gow2 000442fc  the play state's two switches (0x57675c, 0x576760) as bits 0 / 1
u32 play_switches2() {
    u32 r = u32(g_0057675c) != 0 ? 1u : 0u;
    if (u32(g_00576760) != 0) r |= 2u;
    return r & 3u;
}

// @gow2 00044354  (GOW1 the settings bytes of save_snapshot_write) the play state: the seconds played, the switches,
// the difficulty and the low bytes of the words 0x57676c..0x57678c
void play_state_snapshot2(u8* dst) {
    w(dst, 0) = u32(g_00576768);
    dst[4] = u8(play_switches2());
    dst[5] = u8(u16(g_005434a0));
    const be<u32>* words[9] = {&g_0057676c, &g_00576770, &g_00576774, &g_00576778, &g_0057677c,
                               &g_00576780, &g_00576784, &g_00576788, &g_0057678c};
    for (u32 i = 0; i < 9; ++i) dst[6 + i] = u8(u32(*words[i]));
}

// @gow2 0002f7c0  the game's options for the save: the bytes of +0x3a4 / +0x3a8 / +0x3ac / +0x3b4 / +0x3c0 / +0x3bc /
// +0x22c / +0x224 / +0x208 / +0x3b0 at +0..+9, the words +0x14..+0x1c at +0x20 and +0x1f3c..+0x1f48 at +0x2c; while the
// flow block's +0x79 is 0xff also +0x1f9c, +0x1fb0, +0x1fc4, +0x1fa0, +0x1fa4 at +0xc..+0x1c (else those zero)
void game_options_snapshot2(u8* g, u8* dst) {
    dst[0] = u8(u32(w(g, 0x3a4)));
    dst[1] = u8(u32(w(g, 0x3a8)));
    dst[2] = u8(u32(w(g, 0x3ac)));
    dst[9] = u8(u32(w(g, 0x3b0)));
    dst[3] = u8(u32(w(g, 0x3b4)));
    dst[4] = u8(u32(w(g, 0x3c0)));
    dst[5] = u8(u32(w(g, 0x3bc)));
    dst[6] = u8(u32(w(g, 0x22c)));
    dst[7] = u8(u32(w(g, 0x224)));
    dst[8] = u8(u32(w(g, 0x208)));
    w(dst, 0x20) = u32(w(g, 0x14));
    w(dst, 0x24) = u32(w(g, 0x18));
    w(dst, 0x28) = u32(w(g, 0x1c));
    w(dst, 0x2c) = u32(w(g, 0x1f3c));
    w(dst, 0x30) = u32(w(g, 0x1f40));
    w(dst, 0x34) = u32(w(g, 0x1f44));
    w(dst, 0x38) = u32(w(g, 0x1f48));
    if (g_00577c30[0x79] != 0xff) {
        w(dst, 0x1c) = 0u;
        w(dst, 0x10) = 0u;
        w(dst, 0xc) = 0u;
        w(dst, 0x14) = 0u;
        w(dst, 0x18) = 0u;
        return;
    }
    w(dst, 0xc) = u32(w(g, 0x1f9c));
    f(dst, 0x10) = f32(f(g, 0x1fb0));
    w(dst, 0x14) = u32(w(g, 0x1fc4));
    w(dst, 0x18) = u32(w(g, 0x1fa0));
    w(dst, 0x1c) = u32(w(g, 0x1fa4));
}

// @gow2 000ce18c  the statistics for the save: 3, then each statistic the table keeps
void stats_snapshot2(u8* dst) {
    w(dst, 0) = 3u;
    u8* out = dst + 4;
    for (u32 i = 0; i < 22; ++i) {
        if (!kStatKept[i]) continue;
        w(out, 0) = u32(w(reinterpret_cast<u8*>(&g_0058b930) + 4, i * 4));
        out += 4;
    }
}

// @gow2 000cab5c  (GOW1 save_snapshot_write 0xb69b0) the snapshot taken and written; the seconds played kept
void save_snapshot_write2() {
    player_state_snapshot2(snap(0x8830));
    follow_cam_snapshot2(snap(0x88d0));
    music_snapshot2(snap(0x8ce0));
    script_state_snapshot2(snap(0x8dc8));
    flow_state_snapshot2(snap(0x8f98));
    play_state_snapshot2(snap(0x9030));
    game_options_snapshot2(p8(u32(g_005761f4)), snap(0x9040));
    stats_snapshot2(snap(0x9080));
    stream_write2(snap(0x8830), 0xa0);
    stream_write2(snap(0x88d0), 0x410);
    stream_write2(snap(0x8ce0), 0xe4);
    stream_write2(snap(0x8dc8), 0x1cc);
    stream_write2(snap(0x8f98), 0x98);
    stream_write2(snap(0x9030), 0x10);
    stream_write2(snap(0x9040), 0x3c);
    stream_write2(snap(0x9080), 0x80);
    g_00581910 = u32(g_00576768);
}

// ---------------------------------------------------------------------------------------------------------
// the restore (a restart at the checkpoint: script_entities_frame2's restart block)

// @gow2 00059ce4  (GOW1 hero_cam_restore) the follow camera reset to the snapshot's record
void follow_cam_restore2(const u8* src) { follow_cam_reset2(p8(u32(w(&g_follow_vols2, 0))), src); }

// @gow2 00017c44  the script requests' ten words (0x575194..0x5751b8) cleared
void script_requests_clear2() {
    be<u32>* words[10] = {&g_00575194, &g_00575198, &g_0057519c, &g_005751a0, &g_005751a4,
                          &g_005751a8, &g_005751ac, &g_005751b0, &g_005751b4, &g_005751b8};
    for (be<u32>* p : words) *p = 0u;
}

// @gow2 0001bd9c  (GOW1 script_state_restore 0x19210) the script variables (+0x14c..+0x317) back from the snapshot,
// the requests cleared first; a restart (0x577e1c clear) keeps the seen list (+0x186 its count, +0x188 0x190 bytes).
// With +0x172 set the level heap is kept at +0x4c34, and with more than 0x34b44f bytes free in it the request words
// +0x4c24 / +0x4c20 become 0 / 1
void script_state_restore2(const u8* src) {
    script_requests_clear2();
    u8 seen[0x190];
    u16 seen_n = 0;
    if (u32(g_00577e1c) == 0) {
        seen_n = *reinterpret_cast<be<u16>*>(g_00570588 + 0x186);
        std::memmove(seen, g_00570588 + 0x188, 0x190);
    }
    std::memmove(g_00570588 + 0x14c, src, 0x1cc);
    if (u32(g_00577e1c) == 0) {
        *reinterpret_cast<be<u16>*>(g_00570588 + 0x186) = seen_n;
        std::memmove(g_00570588 + 0x188, seen, 0x190);
    }
    if (g_00570588[0x172] == 0) return;
    const u32 heap = g_00576738;
    g_005751bc = heap;
    if (s32(mem::heap_largest_free(ptr<mem::Heap>(heap), 8)) <= 0x34b44f) return;
    g_005751ac = 0u;
    g_005751a8 = 1u;
}

// @gow2 000b4a0c  the game flow block's +4..+0x9b back; the prompt ring (+0x74) pointed at +4 again and the words
// +0, +0x84, +0x88, +0x8c cleared
void flow_state_restore2(const u8* src) {
    std::memmove(g_00577c30 + 4, src, 0x98);
    w(g_00577c30, 0x74) = addr_of(g_00577c30 + 4);
    w(g_00577c30, 0) = 0u;
    w(g_00577c30, 0x8c) = 0u;
    w(g_00577c30, 0x88) = 0u;
    w(g_00577c30, 0x84) = 0u;
}

// @gow2 000447c4  the two control locks from bits 0 / 1
void play_switches_set2(u32 bits) {
    for (s32 i = 0; i < 2; ++i) controls_lock_set2(i, s32((bits >> i) & 1));
}

// @gow2 00044814  the play state back: the switches; on a load (0x577e1c set) also 0x577ea0 cleared, the seconds
// played and the game's +0x20c / +0x228 (byte +0xe); the difficulty from byte 5 (0 while 0x577ea0 is set) and the
// words 0x57676c..0x57678c from bytes 6..0xe
void play_state_restore2(const u8* src) {
    play_switches_set2(src[4]);
    if (u32(g_00577e1c) != 0) {
        g_00577ea0 = 0u;
        g_00576768 = u32(*reinterpret_cast<const be<u32>*>(src));
        w(p8(u32(g_005761f4)), 0x20c) = u32(src[0xe]);
        w(p8(u32(g_005761f4)), 0x228) = u32(src[0xe]);
    }
    g_005434a0 = u16(u32(g_00577ea0) != 0 ? 0 : src[5]);
    be<u32>* words[9] = {&g_0057676c, &g_00576770, &g_00576774, &g_00576778, &g_0057677c,
                         &g_00576780, &g_00576784, &g_00576788, &g_0057678c};
    for (u32 i = 0; i < 9; ++i) *words[i] = u32(src[6 + i]);
}

// @gow2 00033d24  the game's options back. A restart puts back the prompt that was up (a shown message +0xc for
// +0x10 of kind +0x14, else a note +0x18, else a held prompt +0x1c with +0x20..+0x28); a load sets the options
// (music volume +0, sound volume +1, vibration +2, widescreen +3 through their setters; +9 -> +0x3b0, +4 -> +0x3c0,
// sound mode +5 through its setter, +6 -> +0x22c, the words +0x2c..+0x38 -> +0x1f3c..+0x1f48). Both: +0x224 / +0x208
// from bytes 7 / 8, +0x1fec cleared, +0x220 the difficulty, 0x5761c8 cleared. Checked against the asm.
void game_options_restore2(u8* g, const u8* src) {
    auto rs = [src](u32 off) { return s32(*reinterpret_cast<const be<s32>*>(src + off)); };
    if (u32(g_00577e1c) == 0) {
        if (rs(0xc) != 0)
            prompt_queue_show2(rs(0xc), f32(*reinterpret_cast<const be<f32>*>(src + 0x10)), 0, rs(0x14));
        else if (rs(0x18) != 0)
            prompt_queue_note2(rs(0x18), rs(0x14));
        else if (rs(0x1c) != 0)
            prompt_queue_held2(rs(0x1c), rs(0x14), rs(0x20), rs(0x24));
    } else {
        game_music_volume_set2(g, s32(src[0]));
        game_sound_volume_set2(g, s32(src[1]));
        game_vibration_set2(g, s32(src[2]));
        w(g, 0x3b0) = u32(src[9]);
        game_widescreen_set2(g, s32(src[3]));
        w(g, 0x3c0) = u32(src[4]);
        game_sound_mode_set2(g, s32(src[5]));
        w(g, 0x22c) = u32(src[6]);
        for (u32 i = 0; i < 4; ++i) w(g, 0x1f3c + 4 * i) = u32(*reinterpret_cast<const be<u32>*>(src + 0x2c + 4 * i));
    }
    w(g, 0x224) = u32(src[7]);
    w(g, 0x208) = u32(src[8]);
    w(g, 0x1fec) = 0u;
    w(g, 0x220) = u32(s32(s16(u16(g_005434a0))));
    g_005761c8 = 0u;
}

// @gow2 000ce1d8  the kept statistics back (only a version 3 block): a restart leaves statistics 0 and 1 as they
// are; a load sets them, statistic 2 then becoming statistic 1 + 1
void stats_restore2(const u8* src) {
    if (u32(*reinterpret_cast<const be<u32>*>(src)) != 3) return;
    const auto* in = reinterpret_cast<const be<u32>*>(src + 4);
    auto* stats = reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(&g_0058b930) + 4);
    const bool load = u32(g_00577e1c) != 0;
    for (u32 i = 0; i < 22; ++i) {
        if (!kStatKept[i]) continue;
        const u32 v = *in++;
        if (!load) {
            if (i > 1) stats[i] = v;
            continue;
        }
        stats[i] = v;
        if (i == 1) {
            stats[2] = v + 1;
            i = 2;   // the PS3 goes on after statistic 2 (not kept)
        }
    }
}

// @gow2 000caac8  (GOW1 save_snapshot_restore 0xb6a9c) the snapshot put back, piece by piece
void save_snapshot_restore2() {
    player_state_restore2(snap(0x8830));
    follow_cam_restore2(snap(0x88d0));
    music_restore2(snap(0x8ce0));
    script_state_restore2(snap(0x8dc8));
    flow_state_restore2(snap(0x8f98));
    play_state_restore2(snap(0x9030));
    game_options_restore2(p8(u32(g_005761f4)), snap(0x9040));
    stats_restore2(snap(0x9080));
}

}  // namespace gowc::game

