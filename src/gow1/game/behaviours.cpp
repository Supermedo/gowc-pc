// SuperMedo God of War Collection PC - decompiled GOW1: static initializers of packages P09-P11 (music
// playlists, weapon attachments, combat files, the HFSM behaviour classes, magic: 0xb71f8-0xf53d8).
//
// Every HFSM behaviour class file registers its setup function by name in the behaviour setup registry
// (register_behaviour_setup, 0x13bd54): BalanceGeom, Breakable, Creator, Enemy1, HeroBreak, IO_CSM,
// IO_TandF, Player, PushPull, SavePoint.
#include <cstdio>
#include <cstring>
#include <utility>

#include "gow1/vfs/vfs.h"   // g_vfs.heap (0x6d0954; s74: was an unwritten stub g_006d0954)
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/name_hash.h"
#include "gow1/game/berserk_blade.h"
#include "gow1/game/lightning.h"
#include "gow1/game/medusa_head.h"
#include "gow1/game/statics.h"
#include "gow1/game/script_entities.h"
#include "gow1/game/player.h"
#include "engine/game/watched_xform.h"
#include "gow1/game/sub_track.h"
#include "gow1/game/weapon_attachment.h"
#include "gow1/magic/lightning.h"
#include "gow1/game/actor.h"
#include "sdk/libc.h"
// B's functions (relinked from their fn_ bridges)
namespace gowc::game {
void visited_levels_keep_last_two();   // 0xdbf74 visited_levels_b.cpp (Pand00B entered from Pand00A)
void game_instance_destruct(gowc::vfs::TemplateInstance* i);   // game_templates_b.cpp
void game_template_destroy(gowc::vfs::TweakTemplate* t);   // game_templates_b.cpp
void game_template_dtor(gowc::vfs::TweakTemplate* t);   // game_templates_b.cpp
void game_template_free_instance(gowc::vfs::TweakTemplate* t, gowc::vfs::TemplateInstance* i);   // game_templates_b.cpp
void mix_instance_destroy(gowc::vfs::TemplateInstance* i);   // game_templates_b.cpp
void playlist_instance_destroy(gowc::vfs::TemplateInstance* i);   // game_templates_b.cpp
}

// not decompiled yet: tweak-template slots (passed by address)
namespace gowc::game { void mix_test_instance(gowc::u8* t); }   // 0xb8788 (B)
extern "C" {
// the music player's frame (not decompiled yet)
extern gowc::be<gowc::u32> g_player_obj;   // the player object (+4 its actor)
extern gowc::be<gowc::f32> g_0052b74c;             // the frame's step in seconds
extern gowc::be<gowc::f32> g_0052b750;   // the frame's scaled step
extern gowc::u8 g_006cfe0c[0x194];       // the sound settings (+0x40 the 16 group volumes)
extern gowc::be<gowc::s32> g_0050e818;   // the playlist's last random pick (-1)
extern gowc::be<gowc::s32> g_0053960c;   // the level pair's loads still to post (script_requests.cpp 0x2971c)
}
namespace gowc::game {
// game_templates.cpp: every template's slot 0x08 (the same code in each)
void template_instance_drop(vfs::TweakTemplate* t, vfs::TemplateInstance* inst);
}


namespace gowc::engine {
s32 sound_groups_faded(u32 mask);   // sound_bank_loader.cpp (0x1b2a04)
struct C26Obj;   // level_sets.cpp: the class 26 sound objects
u8 c26_obj_paused(C26Obj* o);                          // 0x1aeaec
void c26_obj_set_send(C26Obj* o, s32 volume, u32 send);  // 0x1aebf8
void c26_obj_pause(C26Obj* o);                         // 0x1b063c
void c26_obj_resume(C26Obj* o);                        // 0x1b05b4
void c26_obj_stop(C26Obj* o);                          // 0x1b04a0
void c26_obj_play(C26Obj* o, u32 sound);               // 0x1af2f0
}

namespace gowc::game {

namespace {
struct Vec3 {
    be<f32> x, y, z;
};
GOWC_SIZE(Vec3, 0x0c);
inline void zero(Vec3* v) {
    v->z = 0.0f;
    v->x = 0.0f;
    v->y = 0.0f;
}
}  // namespace

// =========================================================================================================
// 0xb71f8-0xb86b4: two pools and two records of four points

struct Tu000b71f8Record {
    u8 _unk_00[0x18];
    Vec3 points[4];          // +0x18
    u8 _unk_48[0x0c];
};
GOWC_SIZE(Tu000b71f8Record, 0x54);
struct MusicPlayer;
struct MusicChannel;
void music_channel_special_frame(MusicChannel* mc);           // 0xba8b0 behaviours_b2.cpp
void music_player_restore(MusicPlayer* mp, const u8* snap);   // 0xb9e5c behaviours_b2.cpp
struct Tu000b71f8Statics {
    bep<MusicPlayer> player;       // 0x56085c the music player (0xb8f18)
    bep<mem::Pool> pool_a;         // +0x04
    bep<mem::Pool> pool_b;         // +0x08
    Tu000b71f8Record records[2];   // +0x0c
    u8 _unk_b4[0x44];
    bep<vfs::TweakTemplate> mix;        // +0xf8 the "Mix" template
    bep<vfs::TweakTemplate> playlist;   // +0xfc the "PlayList" template
    u8 follow_records;             // +0x100 set: the music follows records[] (0xb9e5c), not its playlist
    u8 _unk_101[3];                // up to 0x560960
};
GOWC_OFFSET(Tu000b71f8Statics, records, 0x0c);
GOWC_SIZE(Tu000b71f8Statics, 0x104);
Tu000b71f8Statics g_tu_000b71f8;   // @gow1 0056085c @gow2-twin 0058b930
MusicPlayer* music_player() { return g_tu_000b71f8.player.get(); }

namespace {
// @gow1 000b847c  a music channel for the save: +0x3c..+0x54 to +0x00, +0x0c..+0x3c to +0x18, +0x00..+0x08 to
// +0x48, the byte +0x54 to +0x50
void music_channel_snapshot(const u8* c, u8* dst) {
    std::memcpy(dst, c + 0x3c, 0x18);
    std::memcpy(dst + 0x18, c + 0x0c, 0x30);
    std::memcpy(dst + 0x48, c, 8);
    dst[0x50] = c[0x54];
}

// @gow1 000b850c
void music_player_snapshot(const u8* p, u8* dst) {
    std::memcpy(dst + 0xa8, p + 0xc0, 4);
    music_channel_snapshot(p, dst);
    music_channel_snapshot(p + 0x60, dst + 0x54);
    std::memcpy(dst + 0xac, p + 0xc4, 8);
    std::memcpy(dst + 0xb4, p + 0xfc, 8);
    std::memcpy(dst + 0xbc, p + 0xcc, 0x2c);
    std::memcpy(dst + 0xe8, p + 0x104, 4);
}
}  // namespace

// @gow1 000b85f8 @gow2-open 000cb800  the music for the save (0xec bytes)
void music_snapshot(u8* dst) { music_player_snapshot(reinterpret_cast<const u8*>(music_player()), dst); }

// @gow1 000b80c0 @gow1 004680f4 @gow2-twin 004ad474 @gow1 0044c8ac @gow2-twin 00491c2c @gow1 00449064 @gow2-twin 0048e3e4 @gow1 0044905c @gow2-twin 0048e3dc @gow1 00448ee8 @gow2-twin 0048e268 @gow1 00448ed8 @gow2-twin 0048e258 @gow1 004354b4 @gow2-twin 0047e0e4 @gow2-twin 00401ec0 @gow1 004354ac @gow2-twin 0047e0dc @gow1 0042afb0 @gow2-twin 003f9fc0 @gow1 00426700 @gow2-twin 00475638 @gow1 004046b0 @gow2-twin 004663e4 @gow1 0039e434 @gow1 0039e428 @gow1 0039e414 @gow1 0038b294 @gow2-twin 004238b8 @gow2-twin 004238c0 @gow2-twin 004238f4 @gow2-twin 004238fc @gow1 0038b258 @gow1 00385bcc @gow2-twin 0041e17c @gow1 00385bc4 @gow1 003835ec @gow2-twin 0041b354 @gow1 003835e4 @gow2-twin 0041b34c @gow1 003835d4 @gow2-twin 0041b33c @gow1 00373b64 @gow1 0036965c @gow1 00368dfc @gow1 00368de8 @gow1 003678c0 @gow1 003630ac @gow2-twin 003ad700 @gow2-twin 003ad70c @gow2-twin 003add10 @gow2-twin 003add74 @gow2-twin 003ae538 @gow2-twin 003ae59c @gow2-twin 003b1ae4 @gow1 00361b58 @gow2-twin 003b2920 @gow2-twin 003b2984 @gow2-twin 003b4058 @gow2-twin 003a7384 @gow2-twin 003a75d4 @gow1 0035b59c @gow2-twin 003a5ed0 @gow2-twin 003b6860 @gow2-twin 003b6868 @gow2-twin 003b6870 @gow1 0034ece8 @gow1 003455b4 @gow2-twin 0039436c @gow1 00272580 @gow2-twin 001939f8 @gow1 001ce90c @gow2-twin 002ba978 @gow1 001cafec @gow2-twin 002b6e0c @gow1 001cafdc @gow2-twin 002b6dfc @gow1 001cafcc @gow2-twin 002b6dec @gow1 001c0548 @gow2-twin 002b4fbc @gow1 001bd758 @gow2-twin 002b226c @gow1 001b6ae0 @gow1 00197538 @gow2-twin 0028dea8 @gow1 00165f3c @gow2-twin 0025bc68 @gow1 0010fa00 @gow2-twin 001878c8 @gow2-twin 00205e40 @gow1 000a2ac8 @gow2-twin 000b45b8
static mem::Pool* tu_000b71f8_no_pool_a() { return nullptr; }
// @gow1 000b8178
static mem::Pool* tu_000b71f8_no_pool_b() { return nullptr; }

// @gow1 000b8608 @gow1 000b86a4
void tu_000b71f8_static_init() {
    g_tu_000b71f8.pool_a = tu_000b71f8_no_pool_a();
    g_tu_000b71f8.pool_b = tu_000b71f8_no_pool_b();
    for (Tu000b71f8Record& r : g_tu_000b71f8.records)
        for (Vec3& p : r.points) zero(&p);
}

namespace {

vfs::TweakTemplate* new_template(const char* name, const vfs::TweakTemplateVt* vt) {
    auto* t = static_cast<vfs::TweakTemplate*>(mem::pool_alloc(vfs::pool_for(0x3c)));
    vfs::tweak_template_construct(t, name);
    t->vt = vt;
    vfs::template_add_instance_name(t);
    return t;
}
void template_slot_0c(vfs::TweakTemplate*) {}   // (0x34c798: nothing)
u32 h(const char* n) { return engine::name_hash_cased(n, 0); }

void* pool_alloc_for(bep<mem::Pool>& pool, u32 size) {
    if (!pool) pool = vfs::pool_for(size);
    return mem::pool_alloc(pool.get());
}

constexpr vfs::InstanceDirVt instance_dir_vt(void (*dtor)(vfs::Object*), void (*destroy)(vfs::Object*),
                                             void (*changed)(vfs::InstanceDir*)) {
    return {{dtor, destroy, vfs::object_set_name, vfs::object_set_hash, vfs::instance_dir_remove_at,
             vfs::instance_dir_remove, vfs::instance_dir_open, vfs::instance_dir_child, vfs::instance_dir_count,
             vfs::instance_dir_erase_at, vfs::dir_erase_quiet},
            changed};
}

// @gow1 000b8818
void* mix_alloc() { return pool_alloc_for(g_tu_000b71f8.pool_a, 0x54); }
// @gow1 000b8120 @gow1 000b80c8
void mix_init(vfs::TemplateInstance* inst, const char*) {
    auto* p = reinterpret_cast<u8*>(inst);
    for (int i = 0; i < 15; ++i) *reinterpret_cast<be<f32>*>(p + 0x14 + 4 * i) = 1024.0f;
    *reinterpret_cast<be<f32>*>(p + 0x50) = 8000.0f;
}
// @gow1 0035e684
void mix_dir_changed(vfs::InstanceDir*) {}
// @gow1 0035f1b8
void mix_dir_destruct(vfs::Object* o) { vfs::instance_dir_destruct(o); }
// @gow1 0035f0dc
void mix_dir_destroy(vfs::Object* o) { vfs::instance_dir_destroy(o); }

const vfs::TemplateInstanceVt k_mix_instance_vt = {gowc::game::game_instance_destruct, gowc::game::mix_instance_destroy, vfs::instance_nothing};   // @gow1 004d2890
const vfs::InstanceDirVt k_mix_dir_vt =
    instance_dir_vt(mix_dir_destruct, mix_dir_destroy, mix_dir_changed);   // @gow1 004d2858

// @gow1 0035eab8  slot 0x10  (init before the instance directory)
vfs::TemplateInstance* mix_make(vfs::TweakTemplate* t, const char* path, const char* name, u32 ref_num) {
    mem::heap_push(gowc::vfs::g_vfs.heap.get());
    auto* inst = static_cast<vfs::TemplateInstance*>(mix_alloc());
    inst->vt = &k_mix_instance_vt;
    std::memset(inst->_04, 0, sizeof inst->_04);
    inst->dir_block = nullptr;   // the base instance's +8 / +0xc cleared too (PS3 zeroes +4..+0xc)
    inst->dir_pool = nullptr;
    inst->uses = 0;
    mix_init(inst, path);
    inst->ref_num = u16(ref_num);
    vfs::instance_dir_create(path, name, t, inst, &k_mix_dir_vt);
    char full[0x80];
    std::snprintf(full, sizeof full, "%s/%s", path, name);
    mem::heap_pop();
    inst->uses = u16(u16(inst->uses) + 1);
    return inst;
}

// @gow1 000b879c
void* playlist_alloc() { return pool_alloc_for(g_tu_000b71f8.pool_b, 0x21c); }
// @gow1 000b9044 @gow1 000b8c4c
void playlist_init(vfs::TemplateInstance* inst, const char*) {
    auto* p = reinterpret_cast<char*>(inst);
    for (int i = 0; i < 20; ++i) std::strncpy(p + 0x14 + 0x18 * i, "", 0x18);
    std::strncpy(p + 0x1f4, "", 0x18);
    *reinterpret_cast<be<f32>*>(p + 0x20c) = 0.0f;
    *reinterpret_cast<be<f32>*>(p + 0x210) = 0.0f;
    *reinterpret_cast<be<u32>*>(p + 0x214) = 0x400;
    *reinterpret_cast<be<u32>*>(p + 0x218) = 0x400;
}
// @gow1 0035e688
void playlist_dir_changed(vfs::InstanceDir*) {}
// @gow1 0035f030
void playlist_dir_destruct(vfs::Object* o) { vfs::instance_dir_destruct(o); }
// @gow1 0035edf8
void playlist_dir_destroy(vfs::Object* o) { vfs::instance_dir_destroy(o); }

const vfs::TemplateInstanceVt k_playlist_instance_vt = {gowc::game::game_instance_destruct, gowc::game::playlist_instance_destroy,
    vfs::instance_nothing};   // @gow1 004d2818
const vfs::InstanceDirVt k_playlist_dir_vt =
    instance_dir_vt(playlist_dir_destruct, playlist_dir_destroy, playlist_dir_changed);   // @gow1 004d27e0

// @gow1 0035ec58  slot 0x10  (init before the instance directory)
vfs::TemplateInstance* playlist_make(vfs::TweakTemplate* t, const char* path, const char* name, u32 ref_num) {
    mem::heap_push(gowc::vfs::g_vfs.heap.get());
    auto* inst = static_cast<vfs::TemplateInstance*>(playlist_alloc());
    inst->vt = &k_playlist_instance_vt;
    std::memset(inst->_04, 0, sizeof inst->_04);
    inst->dir_block = nullptr;   // the base instance's +8 / +0xc cleared too (PS3 zeroes +4..+0xc)
    inst->dir_pool = nullptr;
    inst->uses = 0;
    playlist_init(inst, path);
    inst->ref_num = u16(ref_num);
    vfs::instance_dir_create(path, name, t, inst, &k_playlist_dir_vt);
    char full[0x80];
    std::snprintf(full, sizeof full, "%s/%s", path, name);
    mem::heap_pop();
    inst->uses = u16(u16(inst->uses) + 1);
    return inst;
}

// @gow1 00531658  the mix's volume names
const char* const k_mix_names[16] = {"SFX", "Music", "Mime Dialogue", "Ambient Streams (U1)", "IOP Streams     (U2)",
    "Footsteps       (U3)", "Menu Sounds     (U4)", "Interactives    (U5)", "MPEG            (U6)",
    "Music UW no mod (U7)", "SFX UW pitch    (U8)", "SFX UW no mod   (U9)", "Ambient UW nomod(U10)",
    "IOP UW no mod   (U11)", "Dry Effects     (U12)", "Base Reverb"};

// @gow1 0035e8b4  slot 0x14: an existing Mix instance gets one more use and a directory (values kept)
void mix_add_dir(vfs::TweakTemplate* t, const char* path, const char* name, vfs::TemplateInstance* inst) {
    inst->uses = u16(u16(inst->uses) + 1);
    vfs::instance_dir_create(path, name, t, inst, &k_mix_dir_vt);
    char full[0x80];
    std::snprintf(full, sizeof full, "%s/%s", path, name);
}
// @gow1 0035eed4  slot 0x14: the same for a Playlist instance
void playlist_add_dir(vfs::TweakTemplate* t, const char* path, const char* name, vfs::TemplateInstance* inst) {
    inst->uses = u16(u16(inst->uses) + 1);
    vfs::instance_dir_create(path, name, t, inst, &k_playlist_dir_vt);
    char full[0x80];
    std::snprintf(full, sizeof full, "%s/%s", path, name);
}

const vfs::TweakTemplateVt k_mix_vt = {gowc::game::game_template_dtor, gowc::game::game_template_destroy, reinterpret_cast<void (*)(::gowc::vfs::TweakTemplate*)>(::gowc::game::template_instance_drop), template_slot_0c,
    reinterpret_cast<void (*)(vfs::TweakTemplate*)>(mix_make), reinterpret_cast<void (*)(vfs::TweakTemplate*)>(mix_add_dir), reinterpret_cast<void (*)(gowc::vfs::TweakTemplate*)>(gowc::game::game_template_free_instance)};   // @gow1 004d2830
const vfs::TweakTemplateVt k_playlist_vt = {gowc::game::game_template_dtor, gowc::game::game_template_destroy, reinterpret_cast<void (*)(::gowc::vfs::TweakTemplate*)>(::gowc::game::template_instance_drop), template_slot_0c,
    reinterpret_cast<void (*)(vfs::TweakTemplate*)>(playlist_make), reinterpret_cast<void (*)(vfs::TweakTemplate*)>(playlist_add_dir), reinterpret_cast<void (*)(gowc::vfs::TweakTemplate*)>(gowc::game::game_template_free_instance)};   // @gow1 004d27b8

// @gow1 000b9788  the "Mix" tweak template: sixteen volumes and a "Test Instance" action
void mix_template_init() {
    mem::heap_push(gowc::vfs::g_vfs.heap.get());
    vfs::TweakTemplate* t = new_template("Mix", &k_mix_vt);
    g_tu_000b71f8.mix = t;
    vfs::TemplateDir* dir = t->dir.get();
    auto* a = static_cast<vfs::Action*>(mem::pool_alloc(vfs::pool_for(sizeof(vfs::Action))));
    vfs::object_construct(a, "Test Instance", 1);
    a->vt = &vfs::k_action_base_vt;
    a->fn = reinterpret_cast<void (*)(void* tmpl)>(gowc::game::mix_test_instance);
    a->target = g_tu_000b71f8.mix.get();
    a->_1c = 0;
    a->_18 = 0;
    a->vt = &vfs::k_action_vt;
    vfs::dir_add(dir, a);
    static u8 sample[0x60];   // (the PS3 builds it with 0xb8120)
    const u8* b = sample;
    for (int i = 0; i < 16; ++i)   // (the PS3 adds "Base Reverb" after a loop of fifteen)
        vfs::template_add_f32(g_tu_000b71f8.mix.get(), h(k_mix_names[i]), b, b + 0x14 + 4 * i);
    mem::heap_pop();
}

// @gow1 000b953c  the "PlayList" tweak template: twenty tracks, a backing track, waits and volumes
void playlist_template_init() {
    mem::heap_push(gowc::vfs::g_vfs.heap.get());
    vfs::TweakTemplate* t = new_template("PlayList", &k_playlist_vt);
    g_tu_000b71f8.playlist = t;
    static u8 sample[0x220];   // (the PS3 builds it with 0xb9044)
    const u8* b = sample;
    char name[16];
    for (int i = 0; i < 20; ++i) {
        std::sprintf(name, "Track %02i", i);
        vfs::template_add_string_nf(g_tu_000b71f8.playlist.get(), h(name), b, b + 0x14 + 0x18 * i, 0x18);
    }
    vfs::TweakTemplate* p = g_tu_000b71f8.playlist.get();
    vfs::template_add_string_nf(p, h("Backing Track"), b, b + 0x1f4, 0x18);
    vfs::template_add_f32(g_tu_000b71f8.playlist.get(), h("Min Wait"), b, b + 0x20c);
    vfs::template_add_f32(g_tu_000b71f8.playlist.get(), h("Max Wait"), b, b + 0x210);
    vfs::template_add_u32(g_tu_000b71f8.playlist.get(), h("Min Volume"), b, b + 0x214);
    vfs::template_add_u32(g_tu_000b71f8.playlist.get(), h("Max Volume"), b, b + 0x218);
    mem::heap_pop();
}

}  // namespace

// @gow1 000b997c  the music templates
void music_templates_init() {
    mix_template_init();
    playlist_template_init();
}

// =========================================================================================================
// music playlists (0xb86b4-0xbd2d8)

mem::Pool* g_music_playlist_pool;   // @gow1 00560964

// a volume moving to its target: `time` left (seconds), `value` the volume now
struct MusicFade {
    be<f32> target;
    be<f32> time;
    be<f32> value;
};

// MusicChannel::mode
enum : u32 {
    kMusicChannelPlain = 0,
    kMusicChannelCombat = 1,   // layer 2 (send 1) up while the player is engaged
    kMusicChannelSwap = 2,     // layer 1 (send 0) while not engaged, layer 2 while engaged
};

// one of the player's two music channels: a class 26 sound object and four fades
struct MusicChannel {
    be<u32> mode;                 // 0x00 kMusicChannel*
    be<u32> state;                // 0x04 0 idle, 1 paused, 2 on, 3 fading in, 5 fading out to stop, 6 / 7 fading to pause / on (0xb9218)
    bep<engine::Obj> body;        // 0x08 the class 26 object (the sound)
    MusicFade fades[4];           // 0x0c [0] the channel, [1] / [2] its two sends, [3] the master (1)
    char track[0x18];             // 0x3c the track playing
    u8 special;                   // 0x54 set: the channel's frame is 0xba8b0
    u8 _55[3];
    be<u32> _58;                  // 0x58
    be<u32> _5c;                  // 0x5c
};
GOWC_SIZE(MusicChannel, 0x60);

struct MusicPlayer {
    MusicChannel channels[2];     // 0x000
    be<u32> _0c0;                 // 0x0c0
    be<u32> _0c4;                 // 0x0c4
    be<u32> _0c8;                 // 0x0c8
    be<f32> _0cc;                 // 0x0cc
    be<f32> _0d0;                 // 0x0d0
    char playlist[0x18];          // 0x0d4 the playlist's name
    be<f32> _0ec;                 // 0x0ec
    be<f32> _0f0;                 // 0x0f0
    be<u32> _0f4;                 // 0x0f4
    be<u32> _0f8;                 // 0x0f8
    be<u32> _0fc;                 // 0x0fc
    be<f32> _100;                 // 0x100
    be<u32> mix;                  // 0x104 the Mix template instance in use
    be<f32> volumes[16];          // 0x108 its volumes (the Mix instance's +0x14..+0x53)
    be<f32> current[16];          // 0x148 the volumes now (fading to volumes[] over mix_fade)
    be<f32> mix_fade;             // 0x188
};
GOWC_SIZE(MusicPlayer, 0x18c);

// @gow1 000b8294 @gow2-twin 000c9d14 @gow2-twin 000c9d18 @gow2-twin 000c9d1c @gow2-twin 000c9d28 @gow2-twin 000cb5b0 @gow2-twin 000d03d4  (empty; script function 26)
void music_hook_b8294(MusicPlayer*, u32) {}

// @gow1 000b86b4  switches to Mix instance `mix` (made if missing) and copies its volumes
void music_player_set_mix(f32 fade, MusicPlayer* p, u32 mix) {
    p->mix = mix;
    auto* inst = reinterpret_cast<const u8*>(vfs::template_instance(g_tu_000b71f8.mix.get(), u16(mix), true));
    std::memcpy(p->volumes, inst + 0x14, sizeof(p->volumes));
    p->mix_fade = fade;
}

// @gow1 000b8b04 @gow1 000b89bc  an idle channel with its own class 26 object (made with flag 4, then marked fixed)
void music_channel_init(MusicChannel* c) {
    c->body = nullptr;
    c->mode = 0;
    for (int i = 0; i < 3; ++i) {
        c->fades[i].target = 0.0f;
        c->fades[i].time = 0.0f;
        c->fades[i].value = 0.0f;
    }
    c->special = 0;
    c->track[0] = 0;
    c->_58 = 0;
    c->_5c = 0;
    c->fades[3].target = 1.0f;
    c->fades[3].value = 1.0f;
    c->fades[3].time = 0.0f;
    engine::C26Def def;
    engine::c26_def_init_empty(&def);
    def._46 = u16(def._46) | 4;
    engine::ObjClass* m = g_006cffd0[engine::obj_class(def.id)];
    auto* o = static_cast<engine::Obj*>(m->vt->create(m, &def));
    engine::ObjClass* m2 = engine::obj_class_of(o);
    m2->vt->activate(m2, o);
    c->body = o;
    engine::c26_obj_mark_fixed(o);
}

// @gow1 000b8e20 @gow1 000b8f4c
void music_player_construct(MusicPlayer* p) {
    for (MusicChannel& c : p->channels) music_channel_init(&c);
    const f32 zero_f = 0.0f;
    g_tu_000b71f8.player = p;
    p->_0c0 = 0;
    p->_0c8 = 0;
    p->_0cc = zero_f;
    p->_0d0 = zero_f;
    char name[0x18];
    std::strncpy(name, "", sizeof(name));
    name[0x17] = 0;
    std::memcpy(p->playlist, name, sizeof(name));
    p->_0fc = 0;
    p->_100 = zero_f;
    p->_0ec = zero_f;
    p->_0f0 = zero_f;
    p->_0f4 = 0;
    p->_0f8 = 0;
    music_player_set_mix(zero_f, p, 0);
}

// @gow1 000b8f18
void music_player_create() {
    auto* p = static_cast<MusicPlayer*>(mem::alloc(sizeof(MusicPlayer)));
    music_player_construct(p);
}

// @gow1 000b8180  1: one of the player's targets is up and engaged (the actor's slot 0x3c gives an object
// whose +0xc holds the targets: a count at +0x1a0, pointers from +0xd8; a target is up when its +4 object has
// bit 0x80000 at +0xec, engaged when its +0x2fc -> +8 has bit 4 at +0x1c)
u8 music_player_engaged() {
    if (u32(g_player_obj) == 0) return 0;
    auto* actor = ptr<engine::Actor>(*ptr<be<u32>>(u32(g_player_obj) + 4));
    if (!actor) return 0;
    auto* o = reinterpret_cast<u8* (*)(engine::Actor*)>(actor->vt.get()[15])(actor);
    if (!o) return 0;
    u8* list = ptr<u8>(*reinterpret_cast<be<u32>*>(o + 0xc));
    if (!list) return 0;
    const u32 count = list[0x1a0];
    for (u32 i = 0; i < count; ++i) {
        u8* t = ptr<u8>(*reinterpret_cast<be<u32>*>(list + 0xd8 + 4 * i));
        u8* body = ptr<u8>(*reinterpret_cast<be<u32>*>(t + 4));
        if (!body || (u32(*reinterpret_cast<be<u32>*>(body + 0xec)) & 0x80000) == 0) continue;
        u8* a = ptr<u8>(*reinterpret_cast<be<u32>*>(ptr<u8>(*reinterpret_cast<be<u32>*>(t + 0x2fc)) + 8));
        if (u32(*reinterpret_cast<be<u32>*>(a + 0x1c)) & 4) return 1;
    }
    return 0;
}

static engine::C26Obj* sound(MusicChannel* c) { return reinterpret_cast<engine::C26Obj*>(c->body.get()); }

// a send's fade to `target` over two seconds
static void fade_to(MusicFade& f, f32 target) {
    f.target = target;
    f.time = 2.0f;
}

// a send's volume for the sound object: 0..1 as 0..0x400, never 0 while above 0
static s32 music_send_volume(f32 v) {
    const s32 r = s32(v * 1024.0f);
    return r != 0 ? r : (v > 0.0f ? 1 : 0);
}

// @gow1 000baa28  a channel's frame: its state, the sends' targets from the player being engaged, the fades,
// then both sends' volumes to its sound
void music_channel_frame(MusicChannel* c) {
    const f32 step = g_0052b74c;
    if (c->special != 0) {
        music_channel_special_frame(c);
    } else {
        if (u32(c->state) == 1 && !engine::c26_obj_paused(sound(c))) engine::c26_obj_pause(sound(c));   // state 1 holds it paused
        if (u32(c->state) != 0 && !(s8(reinterpret_cast<const u8*>(c->body.get())[0xce]) > 0)) {
            // the sound ended
            c->state = 0;
            char name[0x18];
            std::strncpy(name, "", sizeof(name));
            name[0x17] = 0;
            std::memcpy(c->track, name, sizeof(name));
        }
        const u32 mode = c->mode;
        if (mode == kMusicChannelCombat || mode == kMusicChannelSwap) {
            const bool engaged = music_player_engaged() != 0;
            if (mode == kMusicChannelSwap) {
                if (engaged) {
                    if (f32(c->fades[1].target) > 0.0f) fade_to(c->fades[1], 0.0f);
                } else {
                    if (f32(c->fades[1].target) < 1.0f) fade_to(c->fades[1], 1.0f);
                }
            }
            if (engaged) {
                if (f32(c->fades[2].target) < 1.0f) fade_to(c->fades[2], 1.0f);
            } else {
                if (f32(c->fades[2].target) > 0.0f) fade_to(c->fades[2], 0.0f);
            }
        }
    }
    for (MusicFade& f : c->fades) {
        const f32 t = f.time;
        if (step >= t) {
            f.time = 0.0f;
            f.value = f32(f.target);
        } else {
            const f32 v = f.value;
            f.time = t - step;
            f.value = (step / t) * (f32(f.target) - v) + v;
        }
    }
    const f32 v0 = f32(c->fades[0].value) * f32(c->fades[1].value) * f32(c->fades[3].value);
    const s32 send0 = music_send_volume(v0);
    const f32 v1 = f32(c->fades[3].value) * (f32(c->fades[0].value) * f32(c->fades[2].value));
    const s32 send1 = music_send_volume(v1);
    if (c->special == 0 && (send0 | send1) == 0) {
        switch (u32(c->state)) {
        case 6:   // paused once silent
            engine::c26_obj_pause(sound(c));
            c->state = 1;
            break;
        case 7:
            c->state = 2;
            break;
        case 5: {   // stop once silent
            engine::c26_obj_stop(sound(c));
            char name[0x18];
            std::strncpy(name, "", sizeof(name));
            name[0x17] = 0;
            std::memcpy(c->track, name, sizeof(name));
            break;
        }
        default:
            break;
        }
    }
    engine::c26_obj_set_send(sound(c), send0, 0);
    engine::c26_obj_set_send(sound(c), send1, 1);
}

static void clear_track(MusicChannel* c) {
    char name[0x18];
    std::strncpy(name, "", sizeof(name));
    name[0x17] = 0;
    std::memcpy(c->track, name, sizeof(name));
}

// @gow1 000b9218  a channel to `state` (MusicChannel::state), its own fade (fades[0]) over `fade` seconds
void music_channel_set_state(f32 fade, MusicChannel* c, u32 state) {
    MusicFade& f = c->fades[0];
    if (u32(c->state) == state) {
        if (f32(f.time) > fade) f.time = fade;
        c->state = state;
        return;
    }
    switch (state) {
    case 0:   // off now
        engine::c26_obj_stop(sound(c));
        f.target = 0.0f;
        f.value = 0.0f;
        f.time = 0.0f;
        clear_track(c);
        break;
    case 1:   // paused, silent
        engine::c26_obj_pause(sound(c));
        [[fallthrough]];
    case 2:
        f.target = 0.0f;
        f.value = 0.0f;
        f.time = 0.0f;
        break;
    case 3:   // fading in (out of a pause)
        f.target = 1.0f;
        f.time = fade;
        if (u32(c->state) == 1) engine::c26_obj_resume(sound(c));
        break;
    case 5:   // fading out to off (at once with no fade)
        if (fade == 0.0f) {
            engine::c26_obj_stop(sound(c));
            clear_track(c);
        }
        [[fallthrough]];
    case 6:
    case 7:
        f.target = 0.0f;
        f.time = fade;
        break;
    default:
        break;
    }
    c->state = state;
}

// @gow1 000b8298 @gow2-twin 000cb5b4  one of a channel's fades: to `target` over `time`
void music_fade_set(f32 target, f32 time, MusicChannel* c, u32 i) {
    c->fades[i].time = time;
    c->fades[i].target = target;
}

// @gow1 000b82bc @gow2-open 000cb9a4  a channel's mode set, and its two sends faded at once to what the mode wants now: plain
// both full; combat layer 1 full and layer 2 full only while the player is engaged; swap layer 1 while
// not engaged, layer 2 while engaged (another mode: the sends are left as they are)
void music_channel_mode_set(MusicChannel* c, u32 mode) {
    c->mode = mode;
    const f32 engaged = music_player_engaged() != 0 ? 1.0f : 0.0f;
    if (mode == kMusicChannelCombat) {
        music_fade_set(1.0f, 0.0f, c, 1);
        music_fade_set(engaged, 0.0f, c, 2);
    } else if (mode == kMusicChannelSwap) {
        music_fade_set(1.0f - engaged, 0.0f, c, 1);
        music_fade_set(engaged, 0.0f, c, 2);
    } else if (mode == kMusicChannelPlain) {
        music_fade_set(1.0f, 0.0f, c, 1);
        music_fade_set(1.0f, 0.0f, c, 2);
    }
}

// @gow1 000b8404  the current channel's mode (Internal3 script call)
void music_mode_set(MusicPlayer* p, u32 mode) { music_channel_mode_set(&p->channels[u32(p->_0c0)], mode); }

// @gow1 000b88f4  fades of the current channel (Internal3 script call): for each of fades 0..2 whose bit is
// set in `mask`, to `level` / 1024 over `time`
void music_fades_set(MusicPlayer* p, s32 mask, s32 level, f32 time) {
    for (u32 i = 0; i <= 2; ++i)
        if ((mask >> i) & 1) music_fade_set(f32(s64(level)) * 0.0009765625f, time, &p->channels[u32(p->_0c0)], i);
}

// @gow1 000b843c @gow2-twin 000cb5f0  the master fade back to 1 (over `fade` when the channel was special, which it stops being)
void music_master_reset(f32 fade, MusicChannel* c) {
    if (c->special) {
        c->special = 0;
        c->fades[3].target = 1.0f;
        c->fades[3].time = fade;
        return;
    }
    c->fades[3].target = 1.0f;
    c->fades[3].time = 0.0f;
}

// @gow1 000b94f4  a channel stopped at once
void music_channel_stop_now(MusicChannel* c) {
    music_master_reset(0.0f, c);
    music_channel_set_state(0.0f, c, 0);
}

// @gow1 000b9ae0  `track` on a channel: unless it plays already, the sound looked up in the world's levels'
// frames (first found) and started on the channel's object (its old voices stopped first); then faded in
// over `fade` with both sends full
void music_track_start(f32 fade, MusicChannel* c, const char* track) {
    music_master_reset(0.0f, c);
    if (std::strcmp(track, c->track) != 0) {
        if (s8(reinterpret_cast<u8*>(c->body.get())[0xce]) > 0) music_channel_stop_now(c);   // voices playing
        c->_58 = 0;
        // the world's default level (re-read for every step, as the PS3 does)
        auto worlds = [] {
            engine::LevelSet* w = engine::lset(g_006cffd0[27].get());
            return reinterpret_cast<engine::LevelClass*>(engine::sub_at(w, w->base_slot));
        };
        for (engine::ObjClass* l = engine::level_class_first(worlds()); l;) {
            const u32 snd = engine::frame_find(ptr<void>(u32(*reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(l) + 0x4c))), track);
            c->_58 = snd;
            if (snd) {
                c->_5c = addr_of(l);
                break;
            }
            l = engine::level_class_next(worlds());
        }
        if (!u32(c->_58)) return;
        engine::c26_obj_play(sound(c), u32(c->_58));
        char name[0x18];
        std::strncpy(name, track, sizeof(name));
        name[0x17] = 0;
        std::memcpy(c->track, name, sizeof(name));
    }
    music_channel_set_state(fade, c, 3);
    music_fade_set(1.0f, 0.0f, c, 1);
    music_fade_set(1.0f, 0.0f, c, 2);
}

// @gow1 000b8424 @gow2-twin 000cb5d8  a channel left without its sound: special, its master fade target and time 0
void music_channel_orphan(MusicChannel* c) {
    c->special = 1;
    c->fades[3].target = 0.0f;
    c->fades[3].time = 0.0f;
}

// @gow1 000ba66c  a level goes: a channel playing a track from it looks for the track in the world's other
// levels and restarts it there; none: the channel is orphaned
void music_channel_level_gone(MusicChannel* c, engine::ObjClass* level) {
    if (addr_of(level) != u32(c->_5c) || c->track[0] == 0 || c->special != 0) return;
    auto worlds = [] {
        engine::LevelSet* w = engine::lset(g_006cffd0[27].get());
        return reinterpret_cast<engine::LevelClass*>(engine::sub_at(w, w->base_slot));
    };
    u32 snd = 0;
    for (engine::ObjClass* l = engine::level_class_first(worlds()); l; l = engine::level_class_next(worlds())) {
        if (level == l) continue;
        snd = engine::frame_find(ptr<void>(u32(*reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(l) + 0x4c))), c->track);
        if (snd) {
            c->_58 = snd;
            c->_5c = addr_of(l);
            engine::c26_obj_play(sound(c), snd);
            return;
        }
    }
    if (snd) {   // (never: a find that worked has returned)
        engine::c26_obj_play(sound(c), snd);
        return;
    }
    music_channel_orphan(c);
}

// @gow1 000ba838  both channels (the current one first)
void music_level_gone(MusicPlayer* p, engine::ObjClass* level) {
    music_channel_level_gone(&p->channels[u32(p->_0c0)], level);
    music_channel_level_gone(&p->channels[u32(p->_0c0) ^ 1], level);
}

// @gow1 000ba1dc  a track on the music player: the current channel fades back in if it plays it already,
// else the other channel starts it; with `cross` the old channel fades out to stop. The PS3 passes `cross` in
// r6 (r5 is not used)
void music_play(f32 fade, MusicPlayer* p, const char* track, u32 cross) {
    const u32 cur = u32(p->_0c0);
    if (std::strcmp(track, p->channels[cur].track) == 0) {
        music_channel_set_state(fade, &p->channels[cur], 3);
    } else {
        p->_0c0 = cur ^ 1;
        music_track_start(fade, &p->channels[cur ^ 1], track);
        if (cross) {
            MusicChannel* old = &p->channels[u32(p->_0c0) ^ 1];
            if (u32(old->state) != 5) {
                music_channel_set_state(fade, old, 5);
                p->_0c4 = 0;
                return;
            }
        }
    }
    p->_0c4 = 0;
}

// @gow1 000b9464  both channels off: faded out over `fade` (those not yet fading in or on: at once)
void music_player_stop(MusicPlayer* p, f32 fade) {
    for (MusicChannel& c : p->channels) {
        if (u32(c.state) < 3)
            music_channel_set_state(0.0f, &c, 0);
        else
            music_channel_set_state(fade, &c, 5);
    }
    p->_0c4 = 0;
}

// music states (MusicPlayer::_0c4)
enum : u32 {
    kMusicIdle = 0,
    kMusicPlaylist = 1,   // random tracks of the playlist, a random wait between them
    kMusicSwitch = 2,     // after _0d0 runs out (or the current channel goes quiet) the other channel takes over
    kMusicTrack = 3,      // one track on the current channel
};

// @gow1 000badb0  the music player's frame: the mix fade, the volumes handed to the sound settings, then the
// channels and the state
void music_frame(MusicPlayer* p) {
    if (f32 fade = p->mix_fade; fade >= 0.0f) {
        const f32 left = fade - f32(g_0052b750);
        if (left <= 0.0f) {
            p->mix_fade = -1.0f;
            std::memcpy(p->current, p->volumes, sizeof(p->current));
        } else {
            const f32 k = left / fade;
            for (int i = 0; i < 16; ++i) {
                const f32 to = p->volumes[i];
                p->current[i] = k * (f32(p->current[i]) - to) + to;
            }
            p->mix_fade = left;
        }
    }
    std::memcpy(g_006cfe0c + 0x40, p->current, sizeof(p->current));
    if (engine::sound_groups_faded(2) != 0) return;   // the music group faded out
    if (g_tu_000b71f8.follow_records != 0) {
        music_player_restore(p, reinterpret_cast<const u8*>(&g_tu_000b71f8.records));
        return;
    }
    const u8 engaged = music_player_engaged();
    music_channel_frame(&p->channels[u32(p->_0c0)]);
    music_channel_frame(&p->channels[u32(p->_0c0) ^ 1]);
    switch (u32(p->_0c4)) {
    case kMusicSwitch: {
        if (f32(p->_0d0) > 0.0f) {
            const f32 t = f32(p->_0d0) - f32(g_0052b750);
            p->_0d0 = t;
            if (!(t <= 0.0f)) return;
            p->_0d0 = 0.0f;
        } else if (u32(p->channels[u32(p->_0c0)].state) != 0) {
            return;
        }
        const u32 other = u32(p->_0c0) ^ 1;
        if (u32(p->channels[other].state) != 0) {
            music_channel_set_state(p->_0cc, &p->channels[other], 3);
            p->_0c4 = u32(p->_0c8);
        } else {
            p->_0c4 = 0;
        }
        p->_0c0 = u32(p->_0c0) ^ 1;
        return;
    }
    case kMusicTrack: {
        MusicChannel* c = &p->channels[u32(p->_0c0)];
        const u32 st = c->state;
        if (st > 2 && engaged == 0) {
            music_channel_set_state(p->_0f0, c, p->_0f4);
        } else if (st == 0) {
            if (engaged != 0) music_track_start(0.0f, c, p->playlist);
        } else if (engaged != 0) {
            music_channel_set_state(p->_0ec, c, 3);
        }
        return;
    }
    case kMusicPlaylist: {
        if (u32(p->channels[u32(p->_0c0)].state) != 0) return;
        const f32 wait = f32(p->_100) - f32(g_0052b750);
        p->_100 = wait;
        if (wait >= 0.0f) return;
        auto* list = ptr<u8>(u32(p->_0f8));   // the PlayList instance: 20 tracks of 0x18 at +0x14
        s32 tracks = 0;
        for (u32 i = 0; i < 20; ++i) tracks += list[0x14 + i * 0x18] != 0 ? 1 : 0;
        constexpr f32 kRandScale = 1.0f / 1073741824.0f;   // rand is 0..0x3fffffff
        const f32 span = f32(tracks) * kRandScale;
        s32 pick;
        do {
            pick = s32(span * f32(sdk::rand()) + 0.0f);
        } while (tracks > 2 && pick == s32(g_0050e818));   // never the same track twice (with 3 or more)
        g_0050e818 = pick;
        u32 i = 0;
        for (; i < 20; ++i)
            if (list[0x14 + i * 0x18] != 0 && --pick < 0) break;
        music_track_start(0.0f, &p->channels[u32(p->_0c0)], reinterpret_cast<const char*>(list + 0x14 + i * 0x18));
        const f32 lo = *reinterpret_cast<be<f32>*>(list + 0x20c);   // Min Wait
        const f32 hi = *reinterpret_cast<be<f32>*>(list + 0x210);   // Max Wait
        const f32 range = (hi - lo) * kRandScale;
        p->_100 = f32(sdk::rand()) * range + lo;
        return;
    }
    default:
        return;
    }
}

// @gow1 000bd150
static mem::Pool* music_playlist_no_pool() { return nullptr; }

// @gow1 000bd278 @gow1 000bd2c8 @gow2-open 000cf4ec @gow2-open 000d1978
void music_playlist_static_init() { g_music_playlist_pool = music_playlist_no_pool(); }

// =========================================================================================================
// blood, weapon attachments (0xbd2d8-0xca234)

WeaponAttachmentStatics g_weapon_attachments;   // @gow1 00560a08

// @gow1 000c951c
static mem::Pool* weapon_attachment_no_pool_a() { return nullptr; }
// @gow1 000c9524
static mem::Pool* weapon_attachment_no_pool_b() { return nullptr; }

// @gow1 000ca1c0 @gow1 000ca224 @gow2-open 000e2ad0 @gow2-open 000e5234
void weapon_attachment_static_init() {
    g_weapon_attachments.pool_a = weapon_attachment_no_pool_a();
    g_weapon_attachments.pool_b = weapon_attachment_no_pool_b();
}

// =========================================================================================================
// combat files (0xca234-0xd906c): a fixed array of 121 8-byte entries from the current heap

// CombatFileStatics / g_combat_files (0x560a48), watched_xform_register (0xd8dd4) and watched_xform_unregister
// (0xd8df4): moved to src/engine/game/watched_xform.{h,cpp}

// @gow1 000d8dcc
static mem::Pool* combat_file_no_pool() { return nullptr; }

// @gow1 000d8fa4 @gow1 000d905c @gow2-open 000f18a4
void combat_file_static_init() {
    g_combat_files.entries = static_cast<u8*>(mem::alloc(0x3c8));
    g_combat_files.capacity = 0x79;
    g_combat_files.unk_1c = 0x79;
    g_combat_files.pool = combat_file_no_pool();
}

// destroy path of 0xd8fa4
// @gow1 000d904c @gow2-open 000f8228 @gow2-open 000f8754 @gow2-open 000f8ffc @gow2-open 000f94c8 @gow2-open 000f9994 @gow2-open 000f9cd8 @gow2-open 000fa2a8 @gow2-open 000fa928 @gow2-open 000fadf4 @gow2-open 000fb344 @gow2-open 000fb788 @gow2-open 000fe260 @gow2-open 001019e4 @gow2-open 001048d0 @gow2-open 00141144 @gow2-open 000b4670 @gow2-open 000bd08c @gow2-open 000c4128 @gow2-open 000c6fd4 @gow2-open 000cf4dc @gow2-open 000d1968 @gow2-open 000d5304 @gow2-open 000dee70 @gow2-open 000e1c98 @gow2-open 000e1e78 @gow2-open 000e2ac0 @gow2-open 000e5224 @gow2-open 000f1894 @gow2-open 000f79b8 @gow2-open 000f7e94 @gow2-open 00136cd4
void combat_file_static_term() { mem::free_checked(g_combat_files.entries); }

// =========================================================================================================
// 0xd906c-0xdb9a4: two records of eight lists

VisitedRecord g_visited_records[2];   // @gow1 00561d54  (struct in script_entities.h)

// @gow1 000db88c @gow1 000db994 @gow2-open 000f8238 @gow2-open 000f42c4
void tu_000d906c_static_init() {
    for (VisitedRecord& r : g_visited_records)
        for (ListHead& l : r.lists) init(&l);
}

// the 120 entries before the records (0x5615d0: a count, then 0x10-byte entries)
struct Tu000d906cEntry {
    char name[0x0c];         // +0x00 a level visited (empty: free)
    be<s32> id;              // +0x0c
};
GOWC_SIZE(Tu000d906cEntry, 0x10);

}  // namespace gowc::game
extern "C" gowc::u8 g_005615d0[0x784];
namespace gowc::game {

// @gow1 000db628  empty: the entries (id -1) and both records
void tu_000d906c_reset() {
    *reinterpret_cast<be<u32>*>(g_005615d0) = 0;
    auto* entries = reinterpret_cast<Tu000d906cEntry*>(g_005615d0 + 4);
    for (int i = 0; i < 0x78; ++i) {
        entries[i].id = -1;
        entries[i].name[0] = 0;
    }
    for (VisitedRecord& r : g_visited_records) {
        for (auto& v : r.words) v = 0;
        r.level = nullptr;
        r.entry = 0xffff;
        r.handler_count = 0;
        r.handlers = nullptr;
    }
}

}  // namespace gowc::game
extern "C" {
}
namespace gowc::game {

void record_read(VisitedRecord* r, be<s32>* slot);   // 0xdd378 below

// @gow1 000ddb1c  a level entered: its entry in the visited table found (its record restored) or taken (the
// level's name), and the level kept in the first record, else (another level there) the second
void visited_level_enter(engine::ObjClass* level) {
    auto* count = reinterpret_cast<be<u32>*>(g_005615d0);
    auto* entries = reinterpret_cast<Tu000d906cEntry*>(g_005615d0 + 4);
    VisitedRecord* rec = &g_visited_records[0];
    if (level == rec->level.get()) return;
    if (rec->level) {
        if (level == g_visited_records[1].level.get()) return;
        rec = &g_visited_records[1];
    }
    // the level's definition (+0x34) names it from +0x38, past the record's "WAD_"
    const char* name = ptr<char>(u32(*reinterpret_cast<const be<u32>*>(reinterpret_cast<u8*>(level) + 0x34))) + 0x38;
    s32 i = 0;
    for (; i < 0x78; ++i) {
        Tu000d906cEntry& e = entries[i];
        if (e.name[0] == 0) {
            *count = u32(*count) + 1;
            std::strcpy(e.name, name);
            rec->level = level;
            rec->entry = u16(i);
            if (i != 0 && sdk::stricmp(name, "Pand00B") == 0 && sdk::stricmp(entries[i - 1].name, "Pand00A") == 0)
                visited_levels_keep_last_two();
            return;
        }
        if (std::strcmp(e.name, name) == 0) {
            record_read(rec, &e.id);
            break;
        }
    }
    rec->level = level;
    rec->entry = u16(i);
}

u8* level_perm_or_innermost();   // 0x36de8 level_loader.cpp

// @gow1 000dbec0  the record of a level entered (null: none, or the permanent / innermost level itself)
VisitedRecord* visited_record_of(engine::ObjClass* level) {
    if (addr_of(level_perm_or_innermost()) == addr_of(level)) return nullptr;
    if (g_visited_records[0].level.get() == level) return &g_visited_records[0];
    if (g_visited_records[1].level.get() == level) return &g_visited_records[1];
    return nullptr;
}

// @gow1 000dbf2c @gow2-open 000f46b4  a world level's script entity groups: its record's list 0, else the game's own list
ListHead* level_script_groups(engine::ObjClass* level) {
    if (VisitedRecord* r = visited_record_of(level)) return &r->lists[0];
    return &g_script_entity_lists.owner_list;
}

// @gow1 000db704  the i-th list of script groups in use (null past the end): the records' whose level is in,
// then the game's own
ListHead* script_group_list(s32 i) {
    s32 n = 0;
    if (g_visited_records[0].level) {
        if (i == 0) return &g_visited_records[0].lists[0];
        n = 1;
    }
    if (g_visited_records[1].level) {
        if (i == n) return &g_visited_records[1].lists[0];
        ++n;
    }
    return i == n ? &g_script_entity_lists.owner_list : nullptr;
}

// @gow1 000dc084  a handler into the record's handler array (made on the first one: `count` entries, cleared)
void record_handler_set(VisitedRecord* r, LevelScriptObj* h, u16 count) {
    if (u16(r->handler_count) == 0) {
        r->handler_count = count;
        auto* a = static_cast<bep<LevelScriptObj>*>(mem::alloc(u32(count) << 2));
        r->handlers = a;
        for (s32 i = 0; i < s32(u16(r->handler_count)); ++i) r->handlers.get()[i] = nullptr;
    }
    r->handlers.get()[u16(h->id)] = h;
}

// @gow1 000dc168  a handler out of the record's array
void record_handler_clear(VisitedRecord* r, LevelScriptObj* h) {
    if (!r->handlers) return;
    r->handlers.get()[u16(h->id)] = nullptr;
}

// object_list_destroy (GOW1 0xdb79c): moved to src/engine/game/script_entity_shared.cpp

// --- the saved-state objects' vtables (base 0x4d12f0; the timer's 0x4d2bb0, the instance's 0x4d2c10)

}  // namespace gowc::game
namespace gowc::sdk {
void pure_virtual_called();   // 0x341a70 cxxrt.cpp
}
namespace gowc::engine {
struct PushObject;
const u8* push_object_state(PushObject* p);   // 0x67050 push_pull.cpp
}
namespace gowc::game {
const u8* tandf_state(void* tandf);           // 0x6dc2c effects_misc.cpp
}  // namespace gowc::game
namespace gowc::engine {
struct Chest;
struct InstanceDef;
const u8* chest_state(Chest* c);              // 0x6bd00 chest.cpp
}  // namespace gowc::engine
namespace gowc::game {

namespace {
u32 saved_pure(SavedObj*) {
    sdk::pure_virtual_called();
    return 0;
}
mem::Pool* saved_pool(u32 i) { return g_script_entity_lists.pools[i].get(); }
}  // namespace

// @gow1 0034ddf8 @gow2-twin 0039ba80
void saved_obj_dtor(SavedObj* o);
// @gow1 0034ddc8 @gow2-twin 0039ba50
void saved_obj_destroy(SavedObj* o);
// @gow1 0034d884
void* saved_obj_slot_14(SavedObj*, void*) { return nullptr; }
// @gow1 0034d88c @gow2-twin 0039b55c @gow2-twin 0039b564
engine::Instance* saved_obj_slot_18(SavedObj*, void*, be<u16>*, be<u16>*) { return nullptr; }

// @gow1 0034dea8  (GOW2 0x39bb30 / 0x39ba8c: saved_obj_save2 / saved_obj_load2, src/gow2/game/save_stream2.cpp) the data (data_offset, data_size) into the save stream
void saved_obj_save(SavedObj* o) {
    const u32 off = o->vt->data_offset(o);
    const u32 n = o->vt->data_size(o);
    stream_write(reinterpret_cast<u8*>(o) + off, n);
}

// @gow1 0034de04  ... back from it
void saved_obj_load(SavedObj* o) {
    const u32 off = o->vt->data_offset(o);
    const u32 n = o->vt->data_size(o);
    stream_read(reinterpret_cast<u8*>(o) + off, n);
}

const SavedObjVt g_saved_obj_vt = {   // @gow1 004d12f0 @gow2-twin 005112f0
    saved_obj_dtor, saved_obj_destroy, saved_pure, saved_pure, saved_pure, saved_obj_slot_14,
    saved_obj_slot_18, saved_obj_save, saved_obj_load, nullptr, nullptr, nullptr,
};
void saved_obj_dtor(SavedObj* o) { o->vt = &g_saved_obj_vt; }
void saved_obj_destroy(SavedObj* o) {
    o->vt = &g_saved_obj_vt;
    mem::free_checked(o);
}

// @gow1 00360ba4
void saved_timer_dtor(SavedObj* o) { o->vt = &g_saved_obj_vt; }
// @gow1 00360b74  (0x190f0 inlined: back to pools[7])
// @gow1-inline 000190f0
void saved_timer_destroy(SavedObj* o) {
    o->vt = &g_saved_obj_vt;
    mem::pool_free(saved_pool(7), o);
}
// @gow1 00360a64 @gow2-twin 003a704c
u32 saved_timer_kind(SavedObj*) { return 0x13; }
// @gow1 000db864
u32 saved_timer_data_offset(SavedObj*) { return 0xc; }
// @gow1 00360a6c @gow2-twin 003a7054
u32 saved_timer_data_size(SavedObj*) { return 10; }

const SavedObjVt g_saved_timer_vt = {   // @gow1 004d2bb0 @gow2-twin 005121a0
    saved_timer_dtor, saved_timer_destroy, saved_timer_kind, saved_timer_data_offset, saved_timer_data_size,
    saved_obj_slot_14, saved_obj_slot_18, saved_obj_save, saved_obj_load, nullptr, nullptr, nullptr,
};

// @gow1 00360b2c
void saved_instance_dtor(SavedObj* o) { o->vt = &g_saved_obj_vt; }
// @gow1 00360afc  (0x19150 inlined: back to pools[9])
// @gow1-inline 00019150
void saved_instance_destroy(SavedObj* o) {
    o->vt = &g_saved_obj_vt;
    mem::pool_free(saved_pool(9), o);
}
// @gow1 00360a44 @gow2-twin 003a702c
u32 saved_instance_kind(SavedObj*) { return 0xb; }
// @gow1 000db854
u32 saved_instance_data_offset(SavedObj*) { return 0xc; }
// @gow1 00360a4c @gow2-twin 003a7034 @gow2-twin 003a8d28 @gow2-twin 003aed60
u32 saved_instance_data_size(SavedObj*) { return 0x1c; }

const SavedObjVt g_saved_instance_vt = {   // @gow1 004d2c10 @gow2-twin 00512200
    saved_instance_dtor, saved_instance_destroy, saved_instance_kind, saved_instance_data_offset,
    saved_instance_data_size, saved_obj_slot_14, saved_obj_slot_18, saved_obj_save, saved_obj_load, nullptr,
    nullptr, nullptr,
};

// @gow1 000db76c @gow2-twin 000f403c  the nodes of a list
s32 list_length(const ListHead* head) {
    s32 n = 0;
    for (const ListHead* l = head->next.get(); l != head; l = l->next.get()) ++n;
    return n;
}

// a saved push object / chest / TAndF actor (record lists 5..7): the live object at +0xc, its
// state copied in from +0x16, +0x10 set once it has been
struct SavedLive : SavedObj {
    bep<void> live;              // 0x0c
    be<u32> taken;               // 0x10 1: the state below is the live object's
    u8 _14[2];
    u8 state[0x0e];              // 0x16 (the fog render's byte is at +0x1c)
};
GOWC_SIZE(SavedLive, 0x24);

namespace {
SavedLive* saved_live_of(ListHead* n) { return reinterpret_cast<SavedLive*>(n ? reinterpret_cast<u8*>(n) - 4 : nullptr); }
}  // namespace

// @gow1 000db9a4  the record's saved push objects, chests and TAndF actors take their live
// objects' state
void record_take_live_state(VisitedRecord* r) {
    for (ListHead* n = r->lists[5].next.get(); n != &r->lists[5]; n = n->next.get()) {
        SavedLive* o = saved_live_of(n);
        if (!o->live) continue;
        const u8* st = engine::push_object_state(static_cast<engine::PushObject*>(o->live.get()));
        std::memcpy(o->state, st, 0x0e);
        o->taken = 1;
    }
    for (ListHead* n = r->lists[6].next.get(); n != &r->lists[6]; n = n->next.get()) {
        SavedLive* o = saved_live_of(n);
        if (!o->live) continue;
        const u8* st = engine::chest_state(static_cast<engine::Chest*>(o->live.get()));
        o->taken = 1;
        o->state[6] = st[0];   // +0x1c
    }
    for (ListHead* n = r->lists[7].next.get(); n != &r->lists[7]; n = n->next.get()) {
        SavedLive* o = saved_live_of(n);
        if (!o->live) continue;
        const u8* st = tandf_state(o->live.get());
        std::memcpy(o->state, st, 4);
        o->taken = 1;
    }
}

// ---- a saved chest (record list 6, pools[4], vtable 0x4d2b20): the live chest at +0xc, its node id and
// position (whole units) as the key, its open byte at +0x1c

struct SavedChest : SavedObj {
    bep<void> live;              // 0x0c the chest
    be<u32> taken;               // 0x10 1: the state byte is the chest's
    be<u16> node_id;             // 0x14 the instance definition's node id
    be<s16> x, y;                // 0x16 the instance's position, truncated
    be<u16> z;                   // 0x1a
    u8 open;                     // 0x1c
    u8 _1d[3];
};
GOWC_SIZE(SavedChest, 0x20);

namespace {
s32 trunc_word(f32 v) { return s32(v); }   // fctiwz (the halfword stores keep its low 16 bits)
}  // namespace

// @gow1 00019f30  (the size argument is not used)
void* saved_chest_alloc(u32) { return mem::pool_alloc(saved_pool(4)); }
// @gow1 00019060
void saved_chest_free(void* p) { mem::pool_free(saved_pool(4), p); }

// @gow1 00360c1c
void saved_chest_dtor(SavedObj* o) { o->vt = &g_saved_obj_vt; }
// @gow1 00360bec
void saved_chest_destroy(SavedObj* o) {
    o->vt = &g_saved_obj_vt;
    saved_chest_free(o);
}
// @gow1 00360a94 @gow2-twin 003a707c
u32 saved_chest_kind(SavedObj*) { return 0x1f; }
// @gow1 000db87c @gow1 000db874 @gow2-twin 000f414c @gow2-twin 000f4154 @gow2-twin 000f415c @gow2-twin 000f4164
u32 saved_chest_data_offset(SavedObj*) { return 0x14; }
// @gow1 00360a9c @gow2-twin 003a7094
u32 saved_chest_data_size(SavedObj*) { return 9; }
// @gow1 00028724 @gow1 00028678 @gow2-open 00026054 @gow2-open 00026100 @gow2-open 000261ac @gow2-open 00026258 @gow1 000287d0  read back from the save stream, then taken (also the TAndF entries')
void saved_chest_load(SavedObj* o) {
    const u32 off = o->vt->data_offset(o);
    const u32 n = o->vt->data_size(o);
    stream_read(reinterpret_cast<u8*>(o) + off, n);
    static_cast<SavedChest*>(o)->taken = 1;
}

const SavedObjVt g_saved_chest_vt = {   // @gow1 004d2b20
    saved_chest_dtor, saved_chest_destroy, saved_chest_kind, saved_chest_data_offset, saved_chest_data_size,
    saved_obj_slot_14, saved_obj_slot_18, saved_obj_save, saved_chest_load, nullptr, nullptr, nullptr,
};

namespace {
u16 instance_node_id(engine::Instance* in) {
    auto* def = ptr<engine::InstanceDef>(u32(*reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(in) + 0x1c)));
    return def->node_id;
}
}  // namespace

// @gow1 0001bf60  the saved chest is the instance's: same node id and (whole-unit) position
bool saved_chest_matches(SavedChest* o, engine::Instance* in) {
    if (u16(o->node_id) != instance_node_id(in)) return false;
    if (s16(o->x) != s16(trunc_word(in->local.m[12]))) return false;
    if (s16(o->y) != s16(trunc_word(in->local.m[13]))) return false;
    return ((u32(trunc_word(in->local.m[14])) ^ u16(o->z)) & 0xffff) == 0;
}

// @gow1 0001c008 @gow1 0001b2cc
void saved_chest_construct(SavedChest* o, engine::Instance* in) {
    o->link.next = nullptr;
    o->link.prev = nullptr;
    o->vt = &g_saved_obj_vt;
    o->vt = &g_saved_chest_vt;
    o->taken = 0;
    o->live = nullptr;
    o->node_id = instance_node_id(in);
    o->x = s16(trunc_word(in->local.m[12]));
    o->y = s16(trunc_word(in->local.m[13]));
    o->z = u16(trunc_word(in->local.m[14]));
}

// @gow1 000dc528  the chest's entry in its level's record (found, or added at the end) points at the chest;
// 1 and its saved open byte when that entry was saved (none for the permanent / innermost level)
u32 saved_chest_find(engine::Instance* in, u8* state, engine::Chest* c) {
    engine::ObjClass* c1 = g_006cffd0[1].get();
    auto* lvl = static_cast<u8*>(c1->vt->slot_50(c1, in));
    VisitedRecord* r = visited_record_of(ptr<engine::ObjClass>(u32(*reinterpret_cast<be<u32>*>(lvl + 0x88))));
    if (!r) return 0;
    ListHead* head = &r->lists[6];
    for (ListHead* n = head->next.get(); n != head; n = n->next.get()) {
        auto* o = reinterpret_cast<SavedChest*>(n ? reinterpret_cast<u8*>(n) - 4 : nullptr);
        if (!saved_chest_matches(o, in)) continue;
        o->live = c;
        if (u32(o->taken) == 0) return 0;
        *state = o->open;
        return 1;
    }
    auto* o = static_cast<SavedChest*>(saved_chest_alloc(0x20));
    saved_chest_construct(o, in);
    o->live = c;
    ListHead* tail = head->prev.get();
    head->prev = &o->link;
    o->link.next = head;
    o->link.prev = tail;
    tail->next = &o->link;
    return 0;
}

// A TAndF actor's entry in its level's record (lists[7], 0x1c bytes): keyed by the instance definition's node
// id; its four state bytes (+0x16, the actor's +0x1d0) are what the save stream keeps with the id.
struct SavedTandf : SavedObj {
    bep<void> live;              // 0x0c the TAndF actor
    be<u32> taken;               // 0x10 1: the state is the actor's
    be<u16> node_id;             // 0x14
    u8 state[4];                 // 0x16
    u8 _1a[2];
};
GOWC_SIZE(SavedTandf, 0x1c);

// @gow1 00019f00  (the size argument is not used)
void* saved_tandf_alloc(u32) { return mem::pool_alloc(saved_pool(3)); }
// @gow1 00019030
void saved_tandf_free(void* p) { mem::pool_free(saved_pool(3), p); }
// @gow1 00360c58
void saved_tandf_dtor(SavedObj* o) { o->vt = &g_saved_obj_vt; }
// @gow1 00360c28
void saved_tandf_destroy(SavedObj* o) {
    o->vt = &g_saved_obj_vt;
    saved_tandf_free(o);
}
// @gow1 00360aa4 @gow2-twin 003a708c
u32 saved_tandf_kind(SavedObj*) { return 0x23; }
// @gow1 000db884
u32 saved_tandf_data_offset(SavedObj*) { return 0x14; }
// @gow1 00360aac @gow2-twin 003a70a4
u32 saved_tandf_data_size(SavedObj*) { return 6; }

const SavedObjVt g_saved_tandf_vt = {   // @gow1 004d2af0
    saved_tandf_dtor, saved_tandf_destroy, saved_tandf_kind, saved_tandf_data_offset, saved_tandf_data_size,
    saved_obj_slot_14, saved_obj_slot_18, saved_obj_save, saved_chest_load, nullptr, nullptr, nullptr,
};

// @gow1 000dc360  the TAndF actor's entry in its level's record (found by node id, or added at the end)
// points at the actor; 1 and the saved state bytes when that entry was saved
u32 saved_tandf_find(engine::Instance* in, u8* state, void* actor) {
    engine::ObjClass* c1 = g_006cffd0[1].get();
    auto* lvl = static_cast<u8*>(c1->vt->slot_50(c1, in));
    VisitedRecord* r = visited_record_of(ptr<engine::ObjClass>(u32(*reinterpret_cast<be<u32>*>(lvl + 0x88))));
    if (!r) return 0;
    ListHead* head = &r->lists[7];
    const u16 id = instance_node_id(in);
    for (ListHead* n = head->next.get(); n != head; n = n->next.get()) {
        auto* o = reinterpret_cast<SavedTandf*>(n ? reinterpret_cast<u8*>(n) - 4 : nullptr);
        if (u16(o->node_id) != id) continue;
        o->live = actor;
        if (u32(o->taken) == 0) return 0;
        for (int i = 0; i < 4; ++i) state[i] = o->state[i];
        return 1;
    }
    auto* o = static_cast<SavedTandf*>(saved_tandf_alloc(0x1c));
    o->link.prev = nullptr;
    o->link.next = nullptr;
    o->vt = &g_saved_obj_vt;
    o->live = actor;
    o->vt = &g_saved_tandf_vt;
    o->taken = 0;
    o->node_id = id;
    ListHead* tail = head->prev.get();
    o->link.next = head;
    head->prev = &o->link;
    o->link.prev = tail;
    tail->next = &o->link;
    return 0;
}

// A push object's entry in its level's record (lists[5], kind 0x1b, pools[5], 0x24 bytes): keyed by the
// instance definition's node id; the object's 14 state bytes (+0x16) are what the save stream keeps with it.
struct SavedPush : SavedObj {
    bep<void> live;              // 0x0c the push object
    be<u32> taken;               // 0x10 1: the state is the object's
    be<u16> node_id;             // 0x14
    u8 state[0x0e];              // 0x16
};
GOWC_SIZE(SavedPush, 0x24);

void saved_spawn_dtor(SavedObj* o);          // 0x360be0 script_spawn.cpp (the same code)

// @gow1 00019f60  (the size argument is not used)
void* saved_push_alloc(u32) { return mem::pool_alloc(saved_pool(5)); }
// @gow1 00019090
void saved_push_free(void* p) { mem::pool_free(saved_pool(5), p); }
// @gow1 00360bb0
void saved_push_destroy(SavedObj* o) {
    o->vt = &g_saved_obj_vt;
    saved_push_free(o);
}
// @gow1 00360a84 @gow2-twin 003a706c
u32 saved_push_kind(SavedObj*) { return 0x1b; }
// (0x360a8c, tagged in game_behaviour_types.cpp: the same "return 0x10")
u32 saved_push_data_size(SavedObj*) { return 0x10; }

const SavedObjVt g_saved_push_vt = {   // @gow1 004d2b50
    saved_spawn_dtor, saved_push_destroy, saved_push_kind, saved_chest_data_offset, saved_push_data_size,
    saved_obj_slot_14, saved_obj_slot_18, saved_obj_save, saved_chest_load, nullptr, nullptr, nullptr,
};

// @gow1 000dc6f4  the push object's entry in its level's record (found by node id, or added at the end)
// points at the object; 1 and the saved 14 state bytes when that entry was saved
s32 saved_push_find(engine::Instance* in, u8* state, void* push) {
    engine::ObjClass* c1 = g_006cffd0[1].get();
    auto* lvl = static_cast<u8*>(c1->vt->slot_50(c1, in));
    VisitedRecord* r = visited_record_of(ptr<engine::ObjClass>(u32(*reinterpret_cast<be<u32>*>(lvl + 0x88))));
    if (!r) return 0;
    ListHead* head = &r->lists[5];
    const u16 id = instance_node_id(in);
    for (ListHead* n = head->next.get(); n != head; n = n->next.get()) {
        auto* o = reinterpret_cast<SavedPush*>(n ? reinterpret_cast<u8*>(n) - 4 : nullptr);
        if (u16(o->node_id) != id) continue;
        o->live = push;
        if (u32(o->taken) == 0) return 0;
        for (int i = 0; i < 0x0e; ++i) state[i] = o->state[i];
        return 1;
    }
    auto* o = static_cast<SavedPush*>(saved_push_alloc(0x24));
    o->link.next = nullptr;
    o->link.prev = nullptr;
    o->vt = &g_saved_obj_vt;
    o->live = push;
    o->vt = &g_saved_push_vt;
    o->taken = 0;
    o->node_id = id;
    ListHead* tail = head->prev.get();
    o->link.next = head;
    head->prev = &o->link;
    o->link.prev = tail;
    tail->next = &o->link;
    return 0;
}

// A broken Breakable's entry in its level's record (lists[4], kind 0x17, pools[6], 0x10 bytes): only the
// instance definition's node id; while it is there the Breakable comes back already broken.
struct SavedBroken : SavedObj {
    be<u16> node_id;             // 0x0c
    u8 _0e[2];
};
GOWC_SIZE(SavedBroken, 0x10);

void saved_spawn_dtor(SavedObj* o);          // 0x360c94 script_spawn.cpp (the same code)
u32 saved_spawn_data_offset(SavedObj* o);    // 0xdb86c script_spawn.cpp (the same code)

// @gow1 00019f90  (the size argument is not used)
void* saved_broken_alloc(u32) { return mem::pool_alloc(saved_pool(6)); }
// @gow1 000190c0
void saved_broken_free(void* p) { mem::pool_free(saved_pool(6), p); }
// @gow1 00360c64
void saved_broken_destroy(SavedObj* o) {
    o->vt = &g_saved_obj_vt;
    saved_broken_free(o);
}
// @gow1 00360a74 @gow2-twin 003a705c
u32 saved_broken_kind(SavedObj*) { return 0x17; }
// @gow1 00360a7c @gow2-twin 003a664c @gow2-twin 003a7064 @gow2-twin 003a7074
u32 saved_broken_data_size(SavedObj*) { return 2; }

const SavedObjVt g_saved_broken_vt = {   // @gow1 004d2b80
    saved_spawn_dtor, saved_broken_destroy, saved_broken_kind, saved_spawn_data_offset, saved_broken_data_size,
    saved_obj_slot_14, saved_obj_slot_18, saved_obj_save, saved_obj_load, nullptr, nullptr, nullptr,
};

namespace {
VisitedRecord* instance_record(engine::Instance* in) {
    engine::ObjClass* c1 = g_006cffd0[1].get();
    auto* lvl = static_cast<u8*>(c1->vt->slot_50(c1, in));
    return visited_record_of(ptr<engine::ObjClass>(u32(*reinterpret_cast<be<u32>*>(lvl + 0x88))));
}
}  // namespace

// @gow1 000dc190  the instance's broken entry taken out of its level's record (and destroyed): 1 when it had one
u32 saved_broken_take(engine::Instance* in) {
    VisitedRecord* r = instance_record(in);
    if (!r) return 0;
    ListHead* head = &r->lists[4];
    const u16 id = instance_node_id(in);
    for (ListHead* n = head->next.get(); n != head; n = n->next.get()) {
        auto* o = reinterpret_cast<SavedBroken*>(n ? reinterpret_cast<u8*>(n) - 4 : nullptr);
        if (u16(o->node_id) != id) continue;
        unlink(&o->link);
        o->vt->destroy(o);
        return 1;
    }
    return 0;
}

// @gow1 000dc90c  a broken entry for the instance added at the end of its level's record
void saved_broken_add(engine::Instance* in) {
    VisitedRecord* r = instance_record(in);
    if (!r) return;
    const u16 id = instance_node_id(in);
    auto* o = static_cast<SavedBroken*>(saved_broken_alloc(0x10));
    o->link.prev = nullptr;
    o->link.next = nullptr;
    o->vt = &g_saved_obj_vt;
    o->node_id = id;
    o->vt = &g_saved_broken_vt;
    ListHead* head = &r->lists[4];
    ListHead* tail = head->prev.get();
    o->link.next = head;
    head->prev = &o->link;
    o->link.prev = tail;
    tail->next = &o->link;
}

// @gow1 000dc9e0 @gow2-open 000f5c20  a record list into the save stream: its count, then each object's data; with `destroy`
// the objects are destroyed and the list emptied
void saved_list_write(ListHead* head, s32 destroy) {
    const be<s32> count = list_length(head);
    stream_write(&count, 4);
    for (ListHead* n = head->next.get(); n != head;) {
        auto* o = reinterpret_cast<SavedObj*>(n ? reinterpret_cast<u8*>(n) - 4 : nullptr);
        o->vt->save(o);
        n = n->next.get();
        if (destroy) o->vt->destroy(o);
    }
    if (destroy) {
        head->prev = head;
        head->next = head;
    }
}

// @gow1 000dcae8  a record into its store slot of the save stream: its words, its seven lists of saved
// state, then each script group (its key, each entity's object kind and data, a 0 byte); with `destroy`
// the saved state and the groups go
void record_write(VisitedRecord* r, be<s32>* slot, s32 destroy) {
    stream_slot_begin(slot);
    stream_write(&r->words[2], 8);
    stream_write(&r->words[2], 8);   // (the same 8 bytes twice, as on the PS3)
    for (int i = 4; i < 8; ++i) {
        const be<u32> w = r->words[i];
        stream_write(&w, 4);
    }
    for (int k = 1; k < 8; ++k) saved_list_write(&r->lists[k], destroy);
    ListHead* groups = &r->lists[0];
    const be<s32> count = list_length(groups);
    stream_write(&count, 4);
    for (ListHead* gn = groups->next.get(); gn != groups; gn = gn->next.get()) {
        auto* g = reinterpret_cast<ScriptGroup*>(gn);
        const be<u32> key = g->key;
        stream_write(&key, 4);
        for (ListHead* en = g->entities.next.get(); en != &g->entities; en = en->next.get()) {
            auto* e = reinterpret_cast<ScriptEntity*>(en);
            if (ScriptObj* o = e->obj.get()) {
                const u8 kind = u8(o->vt->kind(o));
                stream_write(&kind, 1);
                o->vt->save(o);
            } else if (e->instance && e->level) {
                ScriptObj* m = reinterpret_cast<ScriptObj*>(script_entity_saved_obj(e->level.get(), e));
                if (!m) continue;
                const u8 kind = u8(m->vt->kind(m));
                stream_write(&kind, 1);
                m->vt->save(m);
                m->vt->release(m);
            }
        }
        const u8 end = 0;
        stream_write(&end, 1);
    }
    if (destroy) script_groups_destroy(groups);
    stream_slot_end(slot);
}

// @gow1 000dd034  a level that goes: its record (if it has one) keeps its handlers' state and is written to
// the level's store slot (the saved state and groups destroyed), its handlers dropped and destroyed, the
// record emptied
void level_records_release(engine::ObjClass* level) {
    for (VisitedRecord& r : g_visited_records) {
        if (r.level.get() != level) continue;
        level_handlers_save(&r);
        record_take_live_state(&r);
        // the entry's id (0x5615d4 + 0x10 * entry + 0xc; entry 0xffff counts as -1, as on the PS3)
        auto* slot = ptr<be<s32>>(addr_of(g_005615d0) + 4 + u32(0x10 * s32(s16(u16(r.entry)))) + 0xc);
        record_write(&r, slot, 1);
        for (s32 i = 0; i < s32(u16(r.handler_count)); ++i) {
            bep<LevelScriptObj>& h = r.handlers.get()[i];
            LevelScriptObj* o = h.get();
            if (!o) continue;
            script_handler_forget(o);
            o->vt->destroy(o);
            r.handlers.get()[i] = nullptr;
        }
        bep<LevelScriptObj>* handlers = r.handlers.get();
        r.entry = 0xffff;
        r.words[0] = 0;
        r.words[2] = 0;
        r.words[4] = 0;
        r.words[1] = 0;
        r.words[6] = 0;
        r.handler_count = 0;
        r.words[3] = 0;
        r.words[5] = 0;
        r.words[7] = 0;
        if (handlers) mem::free_checked(handlers);
        r.level = nullptr;
        r.handlers = nullptr;
    }
}

struct SavedDelay;
SavedDelay* saved_delay_alloc(u32);                    // 0x19ff0 script_triggers.cpp
void script_group_init(ScriptGroup* g, u32 key);       // 0x1b248 (src/engine/game/script_entity_shared.cpp)
void script_entity_init_obj(ScriptEntity* e, ScriptObj* obj);   // 0x1c084 below

namespace {
// a saved object made for reading back: its links cleared, the base vtable then its own, appended to `head`
// and its data read (its slot 0x20)
void saved_list_read_one(ListHead* head, SavedObj* o, const SavedObjVt* vt) {
    o->link.prev = nullptr;
    o->vt = &g_saved_obj_vt;
    o->vt = vt;
    ListHead* tail = head->prev.get();
    o->link.next = head;
    head->prev = &o->link;
    o->link.prev = tail;
    tail->next = &o->link;
    o->vt->load(o);
}
// the saved push objects', chests' and TAndF actors' extra fields (+0xc live, +0x10 taken) cleared too
void saved_live_read_one(ListHead* head, SavedObj* o, const SavedObjVt* vt) {
    o->link.prev = nullptr;
    o->vt = &g_saved_obj_vt;
    *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(o) + 0x10) = 0;
    o->vt = vt;
    *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(o) + 0x0c) = 0;
    ListHead* tail = head->prev.get();
    o->link.next = head;
    head->prev = &o->link;
    o->link.prev = tail;
    tail->next = &o->link;
    o->vt->load(o);
}
// the next count from the stream, counted down as on the PS3 (`while (n-- > 0)`)
bool count_down(be<s32>* n) {
    const s32 v = *n;
    *n = v - 1;
    return v > 0;
}
}  // namespace

// script_group_init (GOW1 0x1b248 / 0x1b270): moved to src/engine/game/script_entity_shared.cpp

// @gow1 0001c084 @gow1 0001c108  an entity read back from a record: no instance, its saved object `obj`
void script_entity_init_obj(ScriptEntity* e, ScriptObj* obj) {
    e->link.next = nullptr;
    e->link.prev = nullptr;
    e->instance = nullptr;
    e->offset[0] = 0.0f;
    e->offset[3] = 1.0f;
    e->offset[2] = 0.0f;
    e->offset[1] = 0.0f;
    e->timer_refs = 0;
    e->obj = obj;
    e->joint = 0;
    e->id = 0;
    e->level = nullptr;
    e->flags = 0;
    for (int i = 0; i < 12; ++i) {
        e->_30[i] = 0;
        e->_78[i] = 0;
        e->_60[i] = 0xffff;
    }
}

// record_mark_instance 0xdc2c0 moved to src/engine/game/script_entity_shared.cpp (GOW2 0xf517c)

// @gow1 000dd378  a visited level's record read back from its store slot (record_write's mirror; nothing when
// the slot is empty): its words, its seven lists of saved state, then the script groups (each entity's
// saved object by kind: 3 a spawn, 7 a level object, 0 ends the group)
void record_read(VisitedRecord* r, be<s32>* slot) {
    if (stream_slot_size(slot) == 0) return;
    stream_set_current(slot);
    // record_write wrote +0x08 twice; it comes back into +0x00 and +0x08
    stream_read(&r->words[0], 8);
    stream_read(&r->words[2], 8);
    stream_read(&r->words[4], 4);
    stream_read(&r->words[5], 4);
    stream_read(&r->words[6], 4);
    stream_read(&r->words[7], 4);
    be<s32> n;
    stream_read(&n, 4);
    while (count_down(&n))
        saved_list_read_one(&r->lists[1], static_cast<SavedObj*>(saved_instance_alloc(0x28)), &g_saved_instance_vt);
    stream_read(&n, 4);
    while (count_down(&n))
        saved_list_read_one(&r->lists[2], reinterpret_cast<SavedObj*>(saved_delay_alloc(0x18)), &g_saved_delay_vt);
    stream_read(&n, 4);
    while (count_down(&n))
        saved_list_read_one(&r->lists[3], static_cast<SavedObj*>(saved_timer_alloc(0x18)), &g_saved_timer_vt);
    stream_read(&n, 4);
    while (count_down(&n))
        saved_list_read_one(&r->lists[4], static_cast<SavedObj*>(saved_broken_alloc(0x10)), &g_saved_broken_vt);
    stream_read(&n, 4);
    while (count_down(&n))
        saved_live_read_one(&r->lists[5], static_cast<SavedObj*>(saved_push_alloc(0x24)), &g_saved_push_vt);
    stream_read(&n, 4);
    while (count_down(&n))
        saved_live_read_one(&r->lists[6], static_cast<SavedObj*>(saved_chest_alloc(0x20)), &g_saved_chest_vt);
    stream_read(&n, 4);
    while (count_down(&n))
        saved_live_read_one(&r->lists[7], static_cast<SavedObj*>(saved_tandf_alloc(0x1c)), &g_saved_tandf_vt);

    ListHead* groups = &r->lists[0];
    stream_read(&n, 4);
    while (count_down(&n)) {
        be<u32> key;
        stream_read(&key, 4);
        auto* g = script_group_alloc();
        script_group_init(g, key);
        ListHead* gtail = groups->prev.get();
        g->link.next = groups;
        groups->prev = &g->link;
        gtail->next = &g->link;
        g->link.prev = gtail;
        for (;;) {
            u8 kind;
            stream_read(&kind, 1);
            if (kind == 0) break;
            SavedObj* o = nullptr;   // any other kind: a null object (the PS3 reads its vtable at 0)
            if (kind == 3) {
                o = static_cast<SavedObj*>(saved_spawn_alloc(0x34));
                o->link.prev = nullptr;
                o->link.next = nullptr;
                o->vt = &g_saved_obj_vt;
                o->vt = &g_saved_spawn_vt;
            } else if (kind == 7) {
                o = static_cast<SavedObj*>(saved_level_obj_alloc(0x40));
                o->link.prev = nullptr;
                o->link.next = nullptr;
                o->vt = &g_saved_obj_vt;
                o->vt = &g_saved_level_obj_vt;
            }
            o->vt->load(o);
            auto* e = script_entity_alloc();
            script_entity_init_obj(e, reinterpret_cast<ScriptObj*>(o));
            ListHead* etail = g->entities.prev.get();
            e->link.next = &g->entities;
            g->entities.prev = &e->link;
            e->link.prev = etail;
            etail->next = &e->link;
        }
    }
    stream_slot_end_read(slot);
}

// =========================================================================================================
// Pandora (0xdb9a4-0xddf20)

be<s32> g_pandora_00505028 = -1;   // @gow1 00505028


// @gow1 000dce5c  the visited levels saved: the script time, the Pandora word, the script lists' +0xdc, the entry count; each record in use keeps its
// handlers' and live objects' state and is written to its level's store slot; the script variables; then
// each entry: its name (10 bytes), its slot's size and the slot
void records_save() {
    ScriptEntityLists& l = g_script_entity_lists;
    be<u32> w;
    std::memcpy(&w, &l.time, 4);   // (0x539510)
    stream_write(&w, 4);
    w = u32(s32(g_pandora_00505028));
    stream_write(&w, 4);
    w = u32(l._dc);                // (0x539578)
    stream_write(&w, 4);
    auto* count = reinterpret_cast<be<u32>*>(g_005615d0);
    auto* entries = reinterpret_cast<Tu000d906cEntry*>(g_005615d0 + 4);
    w = u32(*count);
    stream_write(&w, 4);
    for (VisitedRecord& r : g_visited_records) {
        if (!r.level) continue;
        level_handlers_save(&r);
        level_handlers_keep_instances(&r);
        record_take_live_state(&r);
        auto* slot = ptr<be<s32>>(addr_of(g_005615d0) + 4 + u32(0x10 * s32(s16(u16(r.entry)))) + 0xc);
        record_write(&r, slot, 0);
    }
    script_vars_save();
    for (s32 i = 0; s32(u32(*count)) > i; ++i) {
        stream_write(entries[i].name, 10);
        const u32 size = stream_slot_size(&entries[i].id);
        w = size;
        stream_write(&w, 4);
        if (size != 0) stream_write_slot(&entries[i].id);
    }
}

void tu_000b6060_clear_pair();   // 0xb60a4 game_start.cpp

// @gow1 000dbce4  (when any level was visited) the script lists, the visited table and both records reset:
// each record's entity groups and its object lists freed
void visited_levels_reset() {
    auto* count = reinterpret_cast<be<u32>*>(g_005615d0);
    if (u32(*count) == 0) return;
    script_lists_clear();
    g_script_entity_lists._dc = 0;
    g_pandora_00505028 = -1;
    g_script_entity_lists._d8 = 0;
    tu_000b6060_clear_pair();
    *count = 0;
    auto* entries = reinterpret_cast<Tu000d906cEntry*>(g_005615d0 + 4);
    for (int i = 0; i < 0x78; ++i) {
        entries[i].id = -1;
        entries[i].name[0] = 0;
    }
    for (VisitedRecord& r : g_visited_records) {
        r.words[2] = 0;
        r.words[0] = 0;
        r.words[3] = 0;
        r.words[1] = 0;
        r.words[4] = 0;
        r.words[6] = 0;
        r.level = nullptr;
        r.words[5] = 0;
        r.words[7] = 0;
        r.entry = 0xffff;
        r.handler_count = 0;
        r.handlers = nullptr;
        for (int k = 1; k < 8; ++k) object_list_destroy(&r.lists[k]);
        script_groups_destroy(&r.lists[0]);
    }
}

void stream_slot_read_new(be<s32>* id, u32 n);   // 0xb6634 game_start.cpp
void script_vars_load();                         // 0x1cd10 script_frame.cpp
s32 level_load_pair(const char* a, const char* b, s32 arg);   // 0x362a4 level_queue.cpp
void script_movie_cancel();                      // 0x18c0c script_requests.cpp
void script_level_changed(s32 slot, s32 arg);    // 0x2971c script_requests.cpp

// @gow1 000dd28c  the visited levels read back (records_save's mirror): the table reset, the restart time
// (written from the script time, read into the word after it: 0x539514), the Pandora word, the lists' +0xdc,
// the entry count, the script variables; then each entry's name and its store slot (its size, then the bytes)
void records_load() {
    visited_levels_reset();
    ScriptEntityLists& l = g_script_entity_lists;
    stream_read(&l.restart_time, 4);
    stream_read(&g_pandora_00505028, 4);
    stream_read(&l._dc, 4);
    auto* count = reinterpret_cast<be<s32>*>(g_005615d0);
    auto* entries = reinterpret_cast<Tu000d906cEntry*>(g_005615d0 + 4);
    stream_read(count, 4);
    script_vars_load();
    for (s32 i = 0; s32(*count) > i; ++i) {
        stream_read(entries[i].name, 10);
        be<u32> size;
        stream_read(&size, 4);
        stream_slot_read_new(&entries[i].id, u32(size));
    }
}

char g_level_pair_names[2][10];   // @gow1 00561e2c the pair of levels to bring in (0x2971c arg 2)
u8 g_level_pair_on[2];            // @gow1 00561e40 their activate flags

// @gow1 000dbba8  the saved pair of levels brought in: the names and flags kept, the loads still to post
// (0x53960c: 2 with both names, else 1), a requested movie dropped, then the first named level (else the
// second) loaded with argument 2; when nothing had to load, the level hook is told at once (arg 2).
// (The PS3 code also handles names == null after its strcpy; every caller passes a buffer.)
void level_pair_restore(const char (*names)[10], const u8* on) {
    for (s32 i = 0; i < 2; ++i) {
        std::strcpy(g_level_pair_names[i], names[i]);   // @lib gow1 00323d20 strcpy
        g_level_pair_on[i] = on[i];
    }
    g_0053960c = (names[0][0] == 0 || names[1][0] == 0) ? 1 : 2;
    script_movie_cancel();
    const char* first = names[0][0] != 0 ? names[0] : names[1];
    if (level_load_pair(first, nullptr, 2) != 0) script_level_changed(0, 2);
}

bep<mem::Pool> g_pandora_pools[3];   // @gow1 00561e48
be<u32> g_wad_info_prefilling;       // @gow1 00561e54

// @gow1 000ddce4
static mem::Pool* pandora_no_pool_0() { return nullptr; }
// @gow1 000ddcec
static mem::Pool* pandora_no_pool_1() { return nullptr; }
// @gow1 000ddcf4
static mem::Pool* pandora_no_pool_2() { return nullptr; }

// @gow1 000ddea4 @gow1 000ddf10 @gow2-open 000f8764 @gow2-open 000f900c @gow2-open 000f94d8 @gow2-open 000f99a4 @gow2-open 000f9ce8
void pandora_static_init() {
    g_pandora_pools[0] = pandora_no_pool_0();
    g_pandora_pools[1] = pandora_no_pool_1();
    g_pandora_pools[2] = pandora_no_pool_2();
}

// =========================================================================================================
// HFSM behaviour classes (0xddf20-0xe087c): one registration each. Setup endian-swaps the type's data.

void swap16(u8* p) { std::swap(p[0], p[1]); }
void swap32(u8* p) {
    std::swap(p[0], p[3]);
    std::swap(p[1], p[2]);
}
u8* setup_data(u32 arg) { return ptr<u8>(arg); }

// @gow1 00361b60
void balance_geom_setup(u32 arg) {
    u8* p = setup_data(arg);
    swap32(p);
    swap32(p + 4);
}
// @gow1 003626e4 @gow2-twin 003a8220
void breakable_setup(u32 arg) { swap32(setup_data(arg)); }
// @gow1 00363110
void creator_setup(u32 arg) { swap32(setup_data(arg)); }
// @gow1 0036366c
void enemy1_setup(u32 arg) {
    u8* p = setup_data(arg);
    swap16(p + 2);
    swap16(p + 0xc);
    swap16(p + 4);
    swap16(p + 6);
    swap16(p + 8);
    swap16(p + 0xa);
}
// @gow1 00366a94
void hero_break_setup(u32) {}
// @gow1 00367130
void io_csm_setup(u32 arg) {
    u8* p = setup_data(arg);
    swap32(p + 4);
    swap32(p);
}
// @gow1 00367980
void io_tandf_setup(u32 arg) {
    u8* p = setup_data(arg);
    swap32(p + 4);
    swap32(p);
}
// @gow1 00368200
void player_hfsm_setup(u32) {}
// @gow1 00368ebc
void push_pull_setup(u32 arg) {
    u8* p = setup_data(arg);
    swap32(p + 4);
    swap32(p);
}
// @gow1 003696c0
void save_point_setup(u32 arg) { swap32(setup_data(arg)); }

// @gow1 000dee94 @gow1 000deee8 @gow2-open 000fa2b8 @gow2-open 000f79c8 @gow2-open 000f7ea4
void balance_geom_static_init() { register_behaviour_setup("BalanceGeom", balance_geom_setup); }
// @gow1 000df1b4 @gow1 000df208 @gow2-open 000fa938
void breakable_static_init() { register_behaviour_setup("Breakable", breakable_setup); }
// @gow1 000df390 @gow1 000df3e4
void creator_static_init() { register_behaviour_setup("Creator", creator_setup); }
// @gow1 000df4e4 @gow1 000df538 @gow2-open 000fae04
void enemy1_static_init() { register_behaviour_setup("Enemy1", enemy1_setup); }
// @gow1 000dfbe8 @gow1 000dfc3c @gow2-open 000fb354
void hero_break_static_init() { register_behaviour_setup("HeroBreak", hero_break_setup); }
// @gow1 000dfd50 @gow1 000dfda4
void io_csm_static_init() { register_behaviour_setup("IO_CSM", io_csm_setup); }
// @gow1 000e0028 @gow1 000e007c @gow2-open 000fb798 @gow2-open 000fb864
void io_tandf_static_init() { register_behaviour_setup("IO_TandF", io_tandf_setup); }
// @gow1 000e02f4 @gow1 000e0348
void player_hfsm_static_init() { register_behaviour_setup("Player", player_hfsm_setup); }
// @gow1 000e0540 @gow1 000e0594
void push_pull_static_init() { register_behaviour_setup("PushPull", push_pull_setup); }
// @gow1 000e0818 @gow1 000e086c
void save_point_static_init() { register_behaviour_setup("SavePoint", save_point_setup); }

// =========================================================================================================
// archer, regen bar, balance meter, grow adult (0xe087c-0xe49e0)

mem::Pool* g_archer_shoot_pool;    // @gow1 00561e88 holds the RegenBar instances (name kept: foe/regen_bar.cpp uses it)
mem::Pool* g_regen_bar_pool;       // @gow1 00561e94 holds the BalanceMeter instances (name kept: foe/balance_meter.cpp)
mem::Pool* g_balance_meter_pool;   // @gow1 00561ea8 holds the GrowChar instances (name kept: foe/grow_timer.cpp)
mem::Pool* g_grow_adult_pool;      // @gow1 00561eb4

// @gow1 000e1254
static mem::Pool* archer_shoot_no_pool() { return nullptr; }
// @gow1 000e125c @gow1 000e12ac
void archer_shoot_static_init() { g_archer_shoot_pool = archer_shoot_no_pool(); }

// @gow1 000e262c
static mem::Pool* regen_bar_no_pool() { return nullptr; }
// @gow1 000e2658 @gow1 000e26a8
void regen_bar_static_init() { g_regen_bar_pool = regen_bar_no_pool(); }

// @gow1 000e2fc4
static mem::Pool* balance_meter_no_pool() { return nullptr; }
// @gow1 000e2fcc @gow1 000e301c @gow2-open 000fe270
void balance_meter_static_init() { g_balance_meter_pool = balance_meter_no_pool(); }

// @gow1 000e4978
static mem::Pool* grow_adult_no_pool() { return nullptr; }
// @gow1 000e4980 @gow1 000e49d0
void grow_adult_static_init() { g_grow_adult_pool = grow_adult_no_pool(); }

// =========================================================================================================
// concussion / timed presses (0xe49e0-0xe74c0): six button sequences of up to five buttons (0xff = end)

struct ConcussionStatics {
    bep<mem::Pool> pool_b;        // +0x00 (0x561ec4)
    bep<mem::Pool> pool_a;        // +0x04 (0x561ec8)
    u8 sequences[6][5];           // +0x08 (0x561ecc)
    u8 _unk_26[0x36];             // up to 0x561f20
};
GOWC_OFFSET(ConcussionStatics, sequences, 0x08);
GOWC_SIZE(ConcussionStatics, 0x5c);
ConcussionStatics g_concussion;   // @gow1 00561ec4

// @gow1 000e6e78
static mem::Pool* concussion_no_pool_a() { return nullptr; }
// @gow1 000e6e80
static mem::Pool* concussion_no_pool_b() { return nullptr; }

// @gow1 000e73c4 @gow1 000e74b0 @gow2-open 001019f4
void concussion_static_init() {
    static const u8 kSequences[6][5] = {
        {4, 1, 0xff, 0xff, 0xff}, {2, 1, 0xff, 0xff, 0xff}, {2, 3, 0xff, 0xff, 0xff},
        {4, 3, 0xff, 0xff, 0xff}, {4, 1, 2, 0xff, 0xff},    {2, 1, 4, 0xff, 0xff},
    };
    std::memcpy(g_concussion.sequences, kSequences, sizeof(kSequences));
    g_concussion.pool_a = concussion_no_pool_a();
    g_concussion.pool_b = concussion_no_pool_b();
}

// =========================================================================================================
// timed press (0xe74c0-0xe8a68)

mem::Pool* g_timed_press_pool;   // @gow1 00561f20

// @gow1 000e8958
static mem::Pool* timed_press_no_pool() { return nullptr; }

// @gow1 000e8a08 @gow1 000e8a58 @gow2-open 001048e0
void timed_press_static_init() { g_timed_press_pool = timed_press_no_pool(); }

// =========================================================================================================
// sub tracks / dust (0xe8a68-0xeac38)

SubTrackState g_sub_track_state;   // @gow1 00561f28 @gow2-twin 0058dad8

// 0x561fc8 is magic::g_lightning_beams (magic/lightning.cpp)

SubTrackRanges g_sub_track_ranges;   // @gow1 00562018

SubTrackParams g_sub_track_params[3];   // @gow1 0056202c

// @gow1 000eaa50 @gow1 000eac28
void sub_track_static_init() {
    for (SubTrackParams& p : g_sub_track_params) {
        p.unk_00[3] = 6.0f;
        p.unk_10[3] = 10.0f;
        p.unk_24[2] = 1.0f;
        p.unk_36 = 0;
        p.unk_00[0] = 10.0f;
        p.unk_00[1] = 10.0f;
        p.unk_00[2] = 3.0f;
        p.unk_10[0] = 1.0f;
        p.unk_10[1] = 1.0f;
        p.unk_10[2] = 5.0f;
        p.unk_20 = 1;
        p.unk_24[0] = 1.0f;
        p.unk_24[1] = 1.0f;
        p.unk_30 = 6;
        p.unk_32 = 0xffff;
        p.unk_34 = 5;
    }
    g_sub_track_ranges.range_b[1] = 0;
    g_sub_track_ranges.range_b[2] = 1000;
    g_sub_track_ranges.range_a[0] = 0;
    g_sub_track_ranges.range_a[1] = 0;
    g_sub_track_ranges.range_a[2] = 1000;
    g_sub_track_ranges.range_b[0] = 0;
    for (magic::LightningBeam& b : magic::g_lightning_beams) {   // (as three floats: +8, +0, +4)
        b.timer = 0.0f;
        b.bolt = nullptr;
        b.target = 0;
    }

    SubTrackState& s = g_sub_track_state;
    s.unk_40 = 0x10000;
    s.unk_48 = -1;
    s.rect_a[2] = 0.5f;   // 0x561f94.. see the table in the struct
    s.rect_a[0] = -0.5f;
    s.rect_b[0] = -0.375f;
    s.rect_b[1] = 0.375f;
    for (auto& row : s.vectors)
        for (auto& v : row) v = 0.0f;
    s.unk_44 = 0;
    for (auto& v : s.unk_4c) v = 0;
    s.unk_68 = 0.0f;
    s.unk_8c = 0.0f;
    s.rect_a[1] = -0.5f;
    s.rect_a[3] = 0.5f;
    s.rect_b[2] = -0.375f;
    s.rect_b[3] = 0.375f;
    s.unk_5c = 0.0f;
    s.unk_98 = 0;
    s.unk_60 = 0.5f;
    s.unk_64 = 1.0f;
}

// =========================================================================================================
// lightning / Medusa's gaze (0xeac38-0xed984): three effect settings with two effect object names

GazeEffectSettings g_gaze_effects[3];   // @gow1 00562110

struct GazePools {
    bep<mem::Pool> pool_b;   // 0x5620f4
    bep<mem::Pool> pool_a;   // 0x5620f8
};
GazePools g_gaze_pools;   // @gow1 005620f4

// @gow1 000ec8b4
static mem::Pool* medusa_gaze_no_pool_a() { return nullptr; }
// @gow1 000ec8bc
static mem::Pool* medusa_gaze_no_pool_b() { return nullptr; }

// @gow1 000ed748 @gow1 000ed974
void medusa_gaze_static_init() {
    for (GazeEffectSettings& g : g_gaze_effects) {
        g.drain = 3.0f;
        g.flash_points = 10.0f;
        g.flash_freeze_factor = 10000;
        g.distance = 12.0f;
        g.allow_flash_freeze = 1;
        g.nuke_points = 10.0f;
        g.allow_nuke = 1;
        g.cone_base_radius = 3.25f;
        g.cone_top_radius = 0.5f;
        g.freeze_factor = 1;
        g.flash_distance = 14.0f;
        g.flash_cone_top_radius = 0.5f;
        g.flash_cone_base_radius = 2.5f;
        std::memcpy(g.beam_object, "goEyeBeam", 10);         // the bytes up to the terminator only
        std::memcpy(g.flash_object, "goMedHeadFlash", 15);
    }
    g_gaze_pools.pool_a = medusa_gaze_no_pool_a();
    g_gaze_pools.pool_b = medusa_gaze_no_pool_b();
}

// =========================================================================================================
// magic (0xed984-0xf23dc)

mem::Pool* g_magic_pool;   // @gow1 00562260

// @gow1 000f2368
static mem::Pool* magic_no_pool() { return nullptr; }

// @gow1 000f237c @gow1 000f23cc
void magic_static_init() { g_magic_pool = magic_no_pool(); }

// =========================================================================================================
// the Berserk blade effect (0xf23dc-0xf53d8)

BerserkBladeStage g_berserk_blade_stages[3];   // @gow1 00562268
mem::Pool* g_berserk_blade_pool;               // @gow1 005622bc

// @gow1 000f52c4
static mem::Pool* berserk_blade_no_pool() { return nullptr; }

// @gow1 000f52cc @gow1 000f53c8
void berserk_blade_static_init() {
    for (BerserkBladeStage& s : g_berserk_blade_stages) {
        s.scale = 1.0f;
        std::memcpy(s.blade_object, "goBerserkBlade", 15);
    }
    g_berserk_blade_pool = berserk_blade_no_pool();
}

}  // namespace gowc::game
