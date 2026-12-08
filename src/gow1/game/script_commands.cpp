// SuperMedo God of War Collection PC - decompiled GOW1: the script commands (SCR_...) the game's units add to
// the current frame's name registry at start-up (0x106ac), with their units' own set-up calls. Each value is
// the native command function.
#include <cstdio>
#include <cstring>

#include "gow1/engine/frame_registry.h"
#include "gow1/foe/foe.h"
#include "gow1/mem/heap.h"
#include "gow1/vfs/tweak_template.h"
#include "gow1/engine/name_hash.h"
#include "gow1/game/berserk_blade.h"
#include "gow1/game/bmi.h"
#include "gow1/game/lightning.h"
#include "gow1/game/medusa_head.h"
#include "gow1/magic/lightning.h"
#include "gow1/magic/medusa_head.h"
#include "gow1/magic/berserk_blade.h"
#include "gow1/magic/play_fx.h"
#include "gow1/magic/raise_dead.h"
#include "gow1/magic/sonic_scream.h"
#include "gow1/magic/thunderbolt.h"
#include "gow1/rope/bmi.h"
#include "gow1/vfs/variables.h"
#include "gow1/vfs/vfs.h"
// B's functions (relinked from their fn_ bridges)
namespace gowc::game {
void game_template_destroy(gowc::vfs::TweakTemplate* t);   // game_templates_b.cpp
void game_template_dtor(gowc::vfs::TweakTemplate* t);   // game_templates_b.cpp
void game_template_free_instance(gowc::vfs::TweakTemplate* t, gowc::vfs::TemplateInstance* i);   // game_templates_b.cpp
}

extern gowc::bep<gowc::vfs::TweakTemplate> g_regen_bar_template;   // the RegenBar template (foe/regen_bar.cpp)

// magic/turn_to_rock.cpp (no header)
namespace gowc::magic {
void scr_un_freeze(engine::C4Obj* o);      // 0xfc178
void scr_turn_to_rock(engine::C4Obj* o);   // 0xfc448
}

namespace gowc::game { vfs::TemplateInstance* spawn_make(vfs::TweakTemplate* t, const char* path, const char* name, u32 ref_num); }
namespace gowc::game { void spawn_add_dir(vfs::TweakTemplate* t, const char* path, const char* name, vfs::TemplateInstance* inst); }
namespace gowc::game { vfs::TemplateInstance* follow_player_make(vfs::TweakTemplate* t, const char* path, const char* name, u32 ref_num); }
namespace gowc::game { void follow_player_add_dir(vfs::TweakTemplate* t, const char* path, const char* name, vfs::TemplateInstance* inst); }
namespace gowc::game { void play_fx_add_dir(vfs::TweakTemplate* t, const char* path, const char* name, vfs::TemplateInstance* inst); }   // 0x36d594 game_templates_b2.cpp
namespace gowc::game { void grow_char_add_dir(gowc::vfs::TweakTemplate* t, const char* p, const char* n, gowc::vfs::TemplateInstance* i); }   // 0x36aa14 (B)
namespace gowc::game { void concussion_add_dir(gowc::vfs::TweakTemplate* t, const char* p, const char* n, gowc::vfs::TemplateInstance* i); }   // 0x36b0c0 (B)
namespace gowc::game { void timed_press_add_dir(gowc::vfs::TweakTemplate* t, const char* p, const char* n, gowc::vfs::TemplateInstance* i); }   // 0x36b630 (B)
namespace gowc::game { void repeat_press_add_dir(gowc::vfs::TweakTemplate* t, const char* p, const char* n, gowc::vfs::TemplateInstance* i); }   // 0x36be04 (B)
namespace gowc::game { void sub_track_add_dir(gowc::vfs::TweakTemplate* t, const char* p, const char* n, gowc::vfs::TemplateInstance* i); }   // 0x36c55c (B)
namespace gowc::game { void eye_attack_add_dir(gowc::vfs::TweakTemplate* t, const char* p, const char* n, gowc::vfs::TemplateInstance* i); }   // 0x36cd48 (B)
extern "C" {
// the BlockMod template's table (0x4d37e8), not decompiled yet
extern gowc::bep<gowc::vfs::TweakTemplate> g_005622cc;   // the BlockMod template
// the RegenBar template's table (0x4d33b0), not decompiled yet
// the GrowChar template's table (0x4d34a0), not decompiled yet
extern gowc::bep<gowc::vfs::TweakTemplate> g_00561eb0;   // the GrowChar template (+8 of 0x561ea8)
// the Concussion template's table (0x4d3518), not decompiled yet
extern gowc::bep<gowc::vfs::TweakTemplate> g_00561ebc;   // the Concussion template (+8 of 0x561eb4)
// the RepeatPress (0x4d3608) and TimedPress (0x4d3590) templates' tables, not decompiled yet
extern gowc::bep<gowc::vfs::TweakTemplate> g_00561f0c;   // the TimedPress template (+0x48 of 0x561ec4)
extern gowc::bep<gowc::vfs::TweakTemplate> g_00561f1c;   // the RepeatPress template (+0x58 of 0x561ec4)
// the SubTrack template's table (0x4d3680), not decompiled yet
extern gowc::bep<gowc::vfs::TweakTemplate> g_00561f24;   // the SubTrack template (+4 of 0x561f20)
// the EyeAttack template's table (0x4d36f8), not decompiled yet
extern gowc::bep<gowc::vfs::TweakTemplate> g_00562238;   // the EyeAttack template (+0x14c of 0x5620ec)
// the FollowPlayer (0x4d3950), SonicScream (0x4d38d8) and Spawn (0x4d3860) templates' tables, not decompiled yet
extern gowc::bep<gowc::vfs::TweakTemplate> g_005624b0;   // the FollowPlayer template (+0xc of 0x5624a4)
extern gowc::bep<gowc::vfs::TweakTemplate> g_005624b4;   // the Spawn template
extern gowc::bep<gowc::vfs::TweakTemplate> g_005624b8;   // the SonicScream template
// the PlayFX template's table (0x4d3770), not decompiled yet
extern gowc::bep<gowc::vfs::TweakTemplate> g_00562264;   // the PlayFX template (+4 of 0x562260)
extern gowc::u8 g_0050e898[0x2c];    // the Lightning settings (data)
extern gowc::u8 g_0050e8c8[0x40];    // the Medusa head settings (data)
extern gowc::u8 g_0050e908[0x4];     // Raise the Dead's "Hit Context"
extern gowc::u8 g_005622d0[];        // Raise the Dead's three stages (data_static_init.cpp sets them)
extern gowc::u8 g_005624c8[];        // the Thunderbolt's three stages (data_static_init.cpp sets them)
extern gowc::u8 g_005056ac[0x60];    // the BMI boss's settings (data)
extern gowc::u8 g_00505088[0x4];
extern gowc::u8 g_0050508c[0x4];
extern gowc::u8 g_00505094[0x4];
extern gowc::u8 g_00505098[0x4];
extern gowc::u8 g_0050509c[0x4];
extern gowc::u8 g_005050a0[0x4];
extern gowc::u8 g_005050a4[0x4];
extern gowc::u8 g_005050a8[0x4];
extern gowc::u8 g_005050ac[0x4];
extern gowc::u8 g_005050b0[0x4];
extern gowc::u8 g_005050b4[0x4];
extern gowc::u8 g_005050b8[0x4];
extern gowc::u8 g_005050bc[0x4];
extern gowc::u8 g_005050c0[0x4];
extern gowc::u8 g_005050c4[0x4];
extern gowc::u8 g_005050c8[0x4];
extern gowc::u8 g_005050cc[0x4];
extern gowc::u8 g_005050d0[0x4];
extern gowc::u8 g_005050d4[0x4];
extern gowc::u8 g_005050d8[0x4];
extern gowc::u8 g_005050dc[0x4];
extern gowc::u8 g_005050e0[0x4];
extern gowc::u8 g_005050e4[0x4];
extern gowc::u8 g_005050e8[0x4];
extern gowc::u8 g_005050ec[0x4];
extern gowc::u8 g_005050f0[0x4];
extern gowc::u8 g_005050f4[0x4];
extern gowc::u8 g_005050f8[0x4];
extern gowc::u8 g_005050fc[0x4];
extern gowc::u8 g_00505100[0x4];
extern gowc::u8 g_00505104[0x4];
extern gowc::u8 g_00505108[0x4];
extern gowc::u8 g_005056a8[2];
}
namespace gowc::game {
// game_templates.cpp: every template's slot 0x08 (the same code in each)
void template_instance_drop(vfs::TweakTemplate* t, vfs::TemplateInstance* inst);
}



namespace gowc::game {

vfs::TemplateInstance* play_fx_make(vfs::TweakTemplate*, const char*, const char*, u32);
vfs::TemplateInstance* concussion_make(vfs::TweakTemplate*, const char*, const char*, u32);
vfs::TemplateInstance* repeat_press_make(vfs::TweakTemplate*, const char*, const char*, u32);
vfs::TemplateInstance* timed_press_make(vfs::TweakTemplate*, const char*, const char*, u32);
vfs::TemplateInstance* grow_char_make(vfs::TweakTemplate*, const char*, const char*, u32);
vfs::TemplateInstance* sub_track_make(vfs::TweakTemplate*, const char*, const char*, u32);
vfs::TemplateInstance* eye_attack_make(vfs::TweakTemplate*, const char*, const char*, u32);

struct OrbTuning;
extern OrbTuning g_orb_tuning;   // effects_misc.cpp (0x53a1f8, 0x58 bytes)
struct OrbEmitterParams;
extern OrbEmitterParams g_orb_emitter_params;   // effects_misc.cpp (0x53a250, the same block's rest)

namespace {

// the Ares camera block 0x53a1f8 + off: the PC keeps it as two globals, so offsets from 0x58 on are in the second
// (s82: "static_friction" .. "mass" at +0x64..+0x84 pointed past g_orb_tuning)
u8* orb_tuning(u32 off = 0) {
    if (off < 0x58) return reinterpret_cast<u8*>(&g_orb_tuning) + off;
    return reinterpret_cast<u8*>(&g_orb_emitter_params) + (off - 0x58);
}

void reg(void* frame, const char* name, void (*command)()) {
    engine::frame_register(frame, name, bfn<void()>::to_addr(command));
}
void reg(void* frame, const char* name, void (*command)(engine::C4Obj*)) {
    engine::frame_register(frame, name, bfn<void(engine::C4Obj*)>::to_addr(command));
}

// @gow1 000f54f4  the Berserk Blade stages' tweak variables, under /Player/BerserkBlade
void berserk_blade_vars_init() {
    const char* dir = "/Player/BerserkBlade";
    vfs::make_dir(dir);
    char name[72];
    for (int i = 0; i < 3; ++i) {
        vfs::end_group(dir);
        std::sprintf(name, "Stage %d Damage Multiplier", i);
        vfs::add_f32(dir, name, &g_berserk_blade_stages[i].scale);
        std::sprintf(name, "Stage %d GO Name", i);
        vfs::add_string(dir, name, g_berserk_blade_stages[i].blade_object, 0x18);
    }
}

// a "BlockMod" instance: how many hits of each move the blocker takes before it may block
struct BlockMod {
    u8 _00[0x14];                // 0x00 (the instance's name at +4)
    be<f32> move_min_block[10];  // 0x14
    be<f32> context_min_block[2];   // 0x3c
    be<u16> move[10];            // 0x44
    be<s16> context[2];          // 0x58
    u8 move_min[10];             // 0x5c
    u8 context_min[2];           // 0x66
    u8 move_limit[10];           // 0x68
    u8 context_limit[2];         // 0x72
};
GOWC_SIZE(BlockMod, 0x74);

// BlockMod instances (vtables 0x4d37d0 / 0x4d3810)
extern const vfs::TemplateInstanceVt k_blockmod_instance_vt;
// @gow1 0036d974
void blockmod_inst_destruct(vfs::TemplateInstance* i) {
    i->vt = &k_blockmod_instance_vt;
    vfs::instance_destruct(i);
}
// @gow1 0036dce8
void blockmod_inst_destroy(vfs::TemplateInstance* i) {
    blockmod_inst_destruct(i);
    magic::berserk_blade_free(i);
}
const vfs::TemplateInstanceVt k_blockmod_instance_vt = {blockmod_inst_destruct, blockmod_inst_destroy,
    vfs::instance_nothing};   // @gow1 004d37d0
// @gow1 0036d970
void blockmod_dir_changed(vfs::InstanceDir*) {}
// @gow1 0036dd94
void blockmod_dir_destruct(vfs::Object* o) { vfs::instance_dir_destruct(o); }
// @gow1 0036de40
void blockmod_dir_destroy(vfs::Object* o) { vfs::instance_dir_destroy(o); }
const vfs::InstanceDirVt k_blockmod_dir_vt = {{blockmod_dir_destruct, blockmod_dir_destroy, vfs::object_set_name,
    vfs::object_set_hash, vfs::instance_dir_remove_at, vfs::instance_dir_remove, vfs::instance_dir_open,
    vfs::instance_dir_child, vfs::instance_dir_count, vfs::instance_dir_erase_at, vfs::dir_erase_quiet},
    blockmod_dir_changed};   // @gow1 004d3810

// a BlockMod's values (inlined into slots 0x10 and 0x14): all zero but the two contexts (-1)
void blockmod_reset(BlockMod* b) {
    for (auto& f : b->move_min_block) f = 0.0f;
    for (auto& f : b->context_min_block) f = 0.0f;
    for (auto& m : b->move) m = 0;
    std::memset(b->move_min, 0, sizeof b->move_min);
    std::memset(b->move_limit, 0, sizeof b->move_limit);
    b->context[0] = -1;
    b->context[1] = -1;
    std::memset(b->context_min, 0, sizeof b->context_min);
    std::memset(b->context_limit, 0, sizeof b->context_limit);
}

// @gow1 0036d9bc  slot 0x10: a BlockMod instance (from the berserk blade's 0x74-byte pool) in its directory,
// all zero but the two contexts (-1)
vfs::TemplateInstance* blockmod_make(vfs::TweakTemplate* t, const char* path, const char* name, u32 ref_num) {
    mem::heap_push(gowc::vfs::g_vfs.heap.get());
    auto* inst = static_cast<vfs::TemplateInstance*>(magic::berserk_blade_alloc());
    inst->vt = &k_blockmod_instance_vt;
    inst->ref_num = u16(ref_num);
    std::memset(inst->_04, 0, sizeof inst->_04);
    inst->dir_block = nullptr;   // the base instance's +8 / +0xc cleared too (PS3 zeroes +4..+0xc)
    inst->dir_pool = nullptr;
    inst->uses = 0;
    vfs::instance_dir_create(path, name, t, inst, &k_blockmod_dir_vt);
    char full[0x80];
    std::snprintf(full, sizeof full, "%s/%s", path, name);
    blockmod_reset(reinterpret_cast<BlockMod*>(inst));
    mem::heap_pop();
    inst->uses = u16(u16(inst->uses) + 1);
    return inst;
}

// @gow1 0036df1c  slot 0x14: an existing instance gets one more use and a directory; its values are reset
void blockmod_add_dir(vfs::TweakTemplate* t, const char* path, const char* name, vfs::TemplateInstance* inst) {
    inst->uses = u16(u16(inst->uses) + 1);
    vfs::instance_dir_create(path, name, t, inst, &k_blockmod_dir_vt);
    char full[0x80];
    std::snprintf(full, sizeof full, "%s/%s", path, name);
    blockmod_reset(reinterpret_cast<BlockMod*>(inst));
}

void blockmod_slot_0c(vfs::TweakTemplate*) {}   // (0x34c798: nothing)
const vfs::TweakTemplateVt k_blockmod_vt = {gowc::game::game_template_dtor, gowc::game::game_template_destroy, reinterpret_cast<void (*)(::gowc::vfs::TweakTemplate*)>(::gowc::game::template_instance_drop), blockmod_slot_0c,
                                            reinterpret_cast<void (*)(vfs::TweakTemplate*)>(blockmod_make), reinterpret_cast<void (*)(vfs::TweakTemplate*)>(blockmod_add_dir), reinterpret_cast<void (*)(gowc::vfs::TweakTemplate*)>(gowc::game::game_template_free_instance)};   // @gow1 004d37e8

// @gow1 000f6780  the "BlockMod" tweak template: per move "Move <i>", " Min", " Min Block", " Limit"; then
// two contexts the same way
void blockmod_template_init() {
    auto* t = static_cast<vfs::TweakTemplate*>(mem::pool_alloc(vfs::pool_for(0x3c)));
    vfs::tweak_template_construct(t, "BlockMod");
    t->vt = &k_blockmod_vt;
    vfs::template_add_instance_name(t);
    g_005622cc = t;
    static BlockMod sample;   // only its field offsets are used
    const BlockMod* b = &sample;
    for (int i = 0; i < 10; ++i) {
        const u32 move = engine::name_hash_cased(engine::int_to_text(i), engine::name_hash_cased("Move ", 0));
        vfs::template_add_u16(t, move, b, &b->move[i]);
        vfs::template_add_u8(t, engine::name_hash_cased(" Min", move), b, &b->move_min[i]);
        vfs::template_add_f32(t, engine::name_hash_cased(" Min Block", move), b, &b->move_min_block[i]);
        vfs::template_add_u8(t, engine::name_hash_cased(" Limit", move), b, &b->move_limit[i]);
    }
    for (int c = 0; c < 2; ++c) {
        const char* names[2][4] = {{"Context 0", "Context 0 Min", "Context 0 Min Block", "Context 0 Limit"},
                                   {"Context 1", "Context 1 Min", "Context 1 Min Block", "Context 1 Limit"}};
        vfs::template_add_s16(t, engine::name_hash_cased(names[c][0], 0), b, &b->context[c]);
        vfs::template_add_u8(t, engine::name_hash_cased(names[c][1], 0), b, &b->context_min[c]);
        vfs::template_add_f32(t, engine::name_hash_cased(names[c][2], 0), b, &b->context_min_block[c]);
        vfs::template_add_u8(t, engine::name_hash_cased(names[c][3], 0), b, &b->context_limit[c]);
        if (c == 0) vfs::template_end_group(t);
    }
}

// RegenBar instances (vtables 0x4d3398 / 0x4d33d8)
extern const vfs::TemplateInstanceVt k_regen_bar_instance_vt;
// @gow1 00369b90
void regen_bar_inst_destruct(vfs::TemplateInstance* i) {
    i->vt = &k_regen_bar_instance_vt;
    vfs::instance_destruct(i);
}
// @gow1 00369904
void regen_bar_inst_destroy(vfs::TemplateInstance* i) {
    regen_bar_inst_destruct(i);
    foe::regen_bar_free(i);
}
const vfs::TemplateInstanceVt k_regen_bar_instance_vt = {regen_bar_inst_destruct, regen_bar_inst_destroy,
    vfs::instance_nothing};   // @gow1 004d3398
// @gow1 00369900
void regen_bar_dir_changed(vfs::InstanceDir*) {}
// @gow1 00369ed8
void regen_bar_dir_destruct(vfs::Object* o) { vfs::instance_dir_destruct(o); }
// @gow1 00369dfc
void regen_bar_dir_destroy(vfs::Object* o) { vfs::instance_dir_destroy(o); }
const vfs::InstanceDirVt k_regen_bar_dir_vt = {{regen_bar_dir_destruct, regen_bar_dir_destroy, vfs::object_set_name,
    vfs::object_set_hash, vfs::instance_dir_remove_at, vfs::instance_dir_remove, vfs::instance_dir_open,
    vfs::instance_dir_child, vfs::instance_dir_count, vfs::instance_dir_erase_at, vfs::dir_erase_quiet},
    regen_bar_dir_changed};   // @gow1 004d33d8

// @gow1 00369bd8  slot 0x10: a RegenBar instance (0x28 bytes from the regen bar pool) in its directory, with
// its defaults (+0x14 / +0x1c 1.0, +0x18 / +0x20 0, the u16s +0x24 / +0x26 0xffff)
vfs::TemplateInstance* regen_bar_make(vfs::TweakTemplate* t, const char* path, const char* name, u32 ref_num) {
    mem::heap_push(gowc::vfs::g_vfs.heap.get());
    auto* inst = static_cast<vfs::TemplateInstance*>(foe::regen_bar_alloc());
    inst->vt = &k_regen_bar_instance_vt;
    inst->ref_num = u16(ref_num);
    std::memset(inst->_04, 0, sizeof inst->_04);
    inst->dir_block = nullptr;
    inst->dir_pool = nullptr;
    inst->uses = 0;
    vfs::instance_dir_create(path, name, t, inst, &k_regen_bar_dir_vt);
    char full[0x80];
    std::snprintf(full, sizeof full, "%s/%s", path, name);
    u8* p = reinterpret_cast<u8*>(inst);
    auto f = [p](u32 off) -> be<f32>& { return *reinterpret_cast<be<f32>*>(p + off); };
    *reinterpret_cast<be<u16>*>(p + 0x26) = 0xffff;
    f(0x18) = 0.0f;
    f(0x20) = 0.0f;
    *reinterpret_cast<be<u16>*>(p + 0x24) = 0xffff;
    f(0x1c) = 1.0f;
    f(0x14) = 1.0f;
    mem::heap_pop();
    inst->uses = u16(u16(inst->uses) + 1);
    return inst;
}

// @gow1 003699f4  slot 0x14: an existing instance gets one more use and a directory; its defaults are set again
void regen_bar_add_dir(vfs::TweakTemplate* t, const char* path, const char* name, vfs::TemplateInstance* inst) {
    inst->uses = u16(u16(inst->uses) + 1);
    vfs::instance_dir_create(path, name, t, inst, &k_regen_bar_dir_vt);
    char full[0x80];
    std::snprintf(full, sizeof full, "%s/%s", path, name);
    u8* p = reinterpret_cast<u8*>(inst);
    auto f = [p](u32 off) -> be<f32>& { return *reinterpret_cast<be<f32>*>(p + off); };
    *reinterpret_cast<be<u16>*>(p + 0x26) = 0xffff;
    *reinterpret_cast<be<u32>*>(p + 0x18) = 0;
    f(0x1c) = 1.0f;
    *reinterpret_cast<be<u32>*>(p + 0x20) = 0;
    f(0x14) = 1.0f;
    *reinterpret_cast<be<u16>*>(p + 0x24) = 0xffff;
}

const vfs::TweakTemplateVt k_regen_bar_vt = {gowc::game::game_template_dtor, gowc::game::game_template_destroy, reinterpret_cast<void (*)(::gowc::vfs::TweakTemplate*)>(::gowc::game::template_instance_drop), blockmod_slot_0c,
                                             reinterpret_cast<void (*)(vfs::TweakTemplate*)>(regen_bar_make), reinterpret_cast<void (*)(vfs::TweakTemplate*)>(regen_bar_add_dir), reinterpret_cast<void (*)(gowc::vfs::TweakTemplate*)>(gowc::game::game_template_free_instance)};   // @gow1 004d33b0

// @gow1 000e1a40  the "RegenBar" tweak template (field offsets of a regen bar instance)
void regen_bar_template_init() {
    auto* t = static_cast<vfs::TweakTemplate*>(mem::pool_alloc(vfs::pool_for(0x3c)));
    vfs::tweak_template_construct(t, "RegenBar");
    t->vt = &k_regen_bar_vt;
    vfs::template_add_instance_name(t);
    g_regen_bar_template = t;
    static u8 sample[0x28];
    const u8* b = sample;
    using engine::name_hash_cased;
    vfs::template_add_f32(t, name_hash_cased("No Regen Time", 0), b, b + 0x18);
    vfs::template_add_f32(t, name_hash_cased("Regen Speed", 0), b, b + 0x14);
    vfs::template_add_f32(t, name_hash_cased("Health Max Pct", 0), b, b + 0x1c);
    vfs::template_add_string(t, name_hash_cased("Regen Sound", 0), b, b + 0x20, 0x18);
    vfs::template_add_s16(t, name_hash_cased("Regen Effect", 0), b, b + 0x24);
    vfs::template_add_s16(t, name_hash_cased("End Effect", 0), b, b + 0x26);
}

const vfs::TweakTemplateVt k_grow_char_vt = {gowc::game::game_template_dtor, gowc::game::game_template_destroy, reinterpret_cast<void (*)(::gowc::vfs::TweakTemplate*)>(::gowc::game::template_instance_drop), blockmod_slot_0c,
                                             reinterpret_cast<void (*)(vfs::TweakTemplate*)>(grow_char_make),
                                             reinterpret_cast<void (*)(gowc::vfs::TweakTemplate*)>(gowc::game::grow_char_add_dir), reinterpret_cast<void (*)(gowc::vfs::TweakTemplate*)>(gowc::game::game_template_free_instance)};   // @gow1 004d34a0

// @gow1 000e39dc  the "GrowChar" tweak template (the PS3 builds a sample instance on the stack, defaults
// "GrowAdult" / "goCerGrow", only for the field offsets)
void grow_char_template_init() {
    auto* t = static_cast<vfs::TweakTemplate*>(mem::pool_alloc(vfs::pool_for(0x3c)));
    vfs::tweak_template_construct(t, "GrowChar");
    t->vt = &k_grow_char_vt;
    vfs::template_add_instance_name(t);
    g_00561eb0 = t;
    static u8 sample[0x5c];
    const u8* b = sample;
    using engine::name_hash_cased;
    vfs::template_add_f32(t, name_hash_cased("ChangeTime", 0), b, b + 0x14);
    vfs::template_add_f32(t, name_hash_cased("ChangeWindow", 0), b, b + 0x18);
    vfs::template_add_f32(t, name_hash_cased("FX Start Mod", 0), b, b + 0x1c);
    vfs::template_add_f32(t, name_hash_cased("FX Start Time", 0), b, b + 0x20);
    vfs::template_add_f32(t, name_hash_cased("Adult Scale", 0), b, b + 0x24);
    vfs::template_add_string_nf(t, name_hash_cased("Adult Entity Name", 0), b, b + 0x29, 0x18);
    vfs::template_add_u8(t, name_hash_cased("Transform Move", 0), b, b + 0x28);
    vfs::template_add_string_nf(t, name_hash_cased("FX Name", 0), b, b + 0x41, 0x18);
}

const vfs::TweakTemplateVt k_concussion_vt = {gowc::game::game_template_dtor, gowc::game::game_template_destroy, reinterpret_cast<void (*)(::gowc::vfs::TweakTemplate*)>(::gowc::game::template_instance_drop), blockmod_slot_0c,
                                              reinterpret_cast<void (*)(vfs::TweakTemplate*)>(concussion_make),
                                              reinterpret_cast<void (*)(gowc::vfs::TweakTemplate*)>(gowc::game::concussion_add_dir), reinterpret_cast<void (*)(gowc::vfs::TweakTemplate*)>(gowc::game::game_template_free_instance)};   // @gow1 004d3518

// @gow1 000e681c  the "Concussion" tweak template (a concussion burst's settings; field offsets of a sample)
void concussion_template_init() {
    auto* t = static_cast<vfs::TweakTemplate*>(mem::pool_alloc(vfs::pool_for(0x3c)));
    vfs::tweak_template_construct(t, "Concussion");
    t->vt = &k_concussion_vt;
    vfs::template_add_instance_name(t);
    g_00561ebc = t;
    static u8 sample[0x80];
    const u8* b = sample;
    using engine::name_hash_cased;
    auto h = [](const char* n) { return name_hash_cased(n, 0); };
    vfs::template_add_string(t, h("Effect Name"), b, b + 0x58, 0x18);
    vfs::template_add_string(t, h("Joint Name"), b, b + 0x5c, 0x18);
    vfs::template_add_choice(t, h("Type"), b, b + 0x54, nullptr, nullptr);   // its list (0x561ec0) unused
    vfs::template_add_bits(t, h("Freeze"), b, b + 0x50, 0x20);
    vfs::template_add_u16(t, h("Freeze Factor"), b, b + 0x56);
    vfs::template_add_f32(t, h("Start Radius"), b, b + 0x34);
    vfs::template_add_f32(t, h("End Radius"), b, b + 0x38);
    vfs::template_add_f32(t, h("Angle"), b, b + 0x40);
    vfs::template_add_f32(t, h("Angle Offset"), b, b + 0x44);
    vfs::template_add_f32(t, h("Duration"), b, b + 0x3c);
    vfs::template_add_s32(t, h("Context"), b, b + 0x48);
    vfs::template_add_s32(t, h("ID"), b, b + 0x4c);
    vfs::template_add_bits(t, h("Scale X"), b, b + 0x50, 0x01);
    vfs::template_add_bits(t, h("Scale Y"), b, b + 0x50, 0x02);
    vfs::template_add_bits(t, h("Scale Z"), b, b + 0x50, 0x04);
    vfs::template_add_bits(t, h("No Orient"), b, b + 0x50, 0x08);
    vfs::template_add_bits(t, h("Link Duration"), b, b + 0x50, 0x10);
    vfs::template_add_bits(t, h("Unblockable"), b, b + 0x50, 0x40);
    vfs::template_add_s8(t, h("Damage"), b, b + 0x2d);
    vfs::template_add_s16(t, h("MFX Template"), b, b + 0x2a);
    vfs::template_add_f16(t, h("Ground Impulse Away"), b, b + 0x18);
    vfs::template_add_f16(t, h("Ground Impulse Up"), b, b + 0x16);
    vfs::template_add_f16(t, h("Ground Impulse Right"), b, b + 0x14);
    vfs::template_add_f16(t, h("Air Impulse Away"), b, b + 0x1e);
    vfs::template_add_f16(t, h("Air Impulse Up"), b, b + 0x1c);
    vfs::template_add_f16(t, h("Air Impulse Right"), b, b + 0x1a);
    vfs::template_add_f16(t, h("Block Impulse Away"), b, b + 0x24);
    vfs::template_add_f16(t, h("Block Impulse Up"), b, b + 0x22);
    vfs::template_add_f16(t, h("Block Impulse Right"), b, b + 0x20);
}

const vfs::TweakTemplateVt k_repeat_press_vt = {gowc::game::game_template_dtor, gowc::game::game_template_destroy, reinterpret_cast<void (*)(::gowc::vfs::TweakTemplate*)>(::gowc::game::template_instance_drop), blockmod_slot_0c,
                                                reinterpret_cast<void (*)(vfs::TweakTemplate*)>(repeat_press_make),
                                                reinterpret_cast<void (*)(gowc::vfs::TweakTemplate*)>(gowc::game::repeat_press_add_dir), reinterpret_cast<void (*)(gowc::vfs::TweakTemplate*)>(gowc::game::game_template_free_instance)};   // @gow1 004d3608

// @gow1 000e8614  the "RepeatPress" tweak template (a button-mash event's settings)
void repeat_press_template_init() {
    auto* t = static_cast<vfs::TweakTemplate*>(mem::pool_alloc(vfs::pool_for(0x3c)));
    vfs::tweak_template_construct(t, "RepeatPress");
    t->vt = &k_repeat_press_vt;
    vfs::template_add_instance_name(t);
    g_00561f1c = t;
    static u8 sample[0x50];
    const u8* b = sample;
    auto h = [](const char* n) { return engine::name_hash_cased(n, 0); };
    vfs::template_add_f32(t, h("Total Time"), b, b + 0x20);
    vfs::template_add_f32(t, h("Forward Amount"), b, b + 0x14);
    vfs::template_add_f32(t, h("Push Back Amount"), b, b + 0x18);
    vfs::template_add_f32(t, h("Slip Tolerance"), b, b + 0x1c);
    vfs::template_add_f32(t, h("Visual Damping"), b, b + 0x24);
    vfs::template_add_f32(t, h("Pressure Factor"), b, b + 0x28);
    vfs::template_add_f32(t, h("Quick Penalty Time"), b, b + 0x2c);
    vfs::template_add_u16(t, h("Fail Move"), b, b + 0x30);
    vfs::template_add_u16(t, h("Pass Move"), b, b + 0x32);
    vfs::template_add_choice(t, h("Button"), b, b + 0x34, nullptr, nullptr);   // (the button list 0x50e874)
    vfs::template_add_string_nf(t, h("Master Replace"), b, b + 0x36, 0x18);
}

const vfs::TweakTemplateVt k_timed_press_vt = {gowc::game::game_template_dtor, gowc::game::game_template_destroy, reinterpret_cast<void (*)(::gowc::vfs::TweakTemplate*)>(::gowc::game::template_instance_drop), blockmod_slot_0c,
                                               reinterpret_cast<void (*)(vfs::TweakTemplate*)>(timed_press_make),
                                               reinterpret_cast<void (*)(gowc::vfs::TweakTemplate*)>(gowc::game::timed_press_add_dir), reinterpret_cast<void (*)(gowc::vfs::TweakTemplate*)>(gowc::game::game_template_free_instance)};   // @gow1 004d3590

// @gow1 000e8468  the "TimedPress" tweak template
void timed_press_template_init() {
    auto* t = static_cast<vfs::TweakTemplate*>(mem::pool_alloc(vfs::pool_for(0x3c)));
    vfs::tweak_template_construct(t, "TimedPress");
    t->vt = &k_timed_press_vt;
    vfs::template_add_instance_name(t);
    g_00561f0c = t;
    static u8 sample[0x48];
    const u8* b = sample;
    auto h = [](const char* n) { return engine::name_hash_cased(n, 0); };
    vfs::template_add_choice(t, h("Button"), b, b + 0x14, nullptr, nullptr);   // (the button list 0x50e874)
    vfs::template_add_string_nf(t, h("On Sound Name"), b, b + 0x17, 0x18);
    vfs::template_add_string_nf(t, h("Press Sound Name"), b, b + 0x2f, 0x18);
    vfs::template_end_group(t);
    vfs::template_add_s8(t, h("Max Wrong Zones"), b, b + 0x16);
}

const vfs::TweakTemplateVt k_sub_track_vt = {gowc::game::game_template_dtor, gowc::game::game_template_destroy, reinterpret_cast<void (*)(::gowc::vfs::TweakTemplate*)>(::gowc::game::template_instance_drop), blockmod_slot_0c,
                                             reinterpret_cast<void (*)(vfs::TweakTemplate*)>(sub_track_make),
                                             reinterpret_cast<void (*)(gowc::vfs::TweakTemplate*)>(gowc::game::sub_track_add_dir), reinterpret_cast<void (*)(gowc::vfs::TweakTemplate*)>(gowc::game::game_template_free_instance)};   // @gow1 004d3680

// @gow1 000e9034  the "SubTrack" tweak template
void sub_track_template_init() {
    auto* t = static_cast<vfs::TweakTemplate*>(mem::pool_alloc(vfs::pool_for(0x3c)));
    vfs::tweak_template_construct(t, "SubTrack");
    t->vt = &k_sub_track_vt;
    vfs::template_add_instance_name(t);
    g_00561f24 = t;
    static u8 sample[0x48];
    const u8* b = sample;
    auto h = [](const char* n) { return engine::name_hash_cased(n, 0); };
    vfs::template_add_f32(t, h("Speed"), b, b + 0x1c);
    vfs::template_add_f32(t, h("TurnFactor"), b, b + 0x20);
    vfs::template_add_f32(t, h("TrackTime"), b, b + 0x14);
    vfs::template_add_f32(t, h("PreRiseTime"), b, b + 0x18);
    vfs::template_add_f32(t, h("UnderRadius"), b, b + 0x24);
    vfs::template_add_bits(t, h("NoYMove"), b, b + 0x28, 1);
    vfs::template_add_string_nf(t, h("IconGOName"), b, b + 0x2c, 0x18);
}

// Poseidon's Rage ("Lightning") settings, 0x50e898
struct LightningTuning {
    be<s16> damage_freq;         // 0x00
    u8 _02[2];
    be<f32> mash_max_spin;       // 0x04
    be<f32> movement_speed;      // 0x08
    be<s16> from_above_bolt_freq;   // 0x0c
    u8 _0e[2];
    char hit_sound[0x18];        // 0x10
    be<s32> hit_context;         // 0x28
};
GOWC_SIZE(LightningTuning, 0x2c);

// @gow1 000ea510  the Lightning tweak variables, under /Player/Lightning
void lightning_vars_init() {
    const char* dir = "/Player/Lightning";
    vfs::make_dir(dir);
    vfs::end_group(dir);
    auto* tune = reinterpret_cast<LightningTuning*>(g_0050e898);
    vfs::add_s16(dir, "Damage Freq", &tune->damage_freq);
    vfs::add_f32(dir, "Mash Max Spin", &tune->mash_max_spin);
    vfs::add_flag(dir, "Allow Movement", &g_sub_track_ranges.allow_movement);
    vfs::add_f32(dir, "Movement Speed", &tune->movement_speed);
    vfs::add_s16(dir, "From Above Bolt Freq", &tune->from_above_bolt_freq);
    vfs::add_string(dir, "Hit Sound", tune->hit_sound, 0x18);
    vfs::add_s32(dir, "Hit Context", &tune->hit_context);
    vfs::add_f16(dir, "Ground Impulse Away", &g_sub_track_ranges.range_a[2]);
    vfs::add_f16(dir, "Ground Impulse Up", &g_sub_track_ranges.range_a[1]);
    vfs::add_f16(dir, "Ground Impulse Right", &g_sub_track_ranges.range_a[0]);
    vfs::add_f16(dir, "Air Impulse Away", &g_sub_track_ranges.range_b[2]);
    vfs::add_f16(dir, "Air Impulse Up", &g_sub_track_ranges.range_b[1]);
    vfs::add_f16(dir, "Air Impulse Right", &g_sub_track_ranges.range_b[0]);
    char name[72];
    auto named = [&](const char* fmt, int i) {
        std::sprintf(name, fmt, i);
        return name;
    };
    for (int i = 0; i < 3; ++i) {
        SubTrackParams& s = g_sub_track_params[i];
        vfs::end_group(dir);
        vfs::add_f32(dir, named("Stage %d Damage Per Second", i), &s.unk_00[0]);
        vfs::add_f32(dir, named("Stage %d Magic Drain", i), &s.unk_00[1]);
        vfs::add_f32(dir, named("Stage %d Duration", i), &s.unk_00[2]);
        vfs::add_f32(dir, named("Stage %d Reach", i), &s.unk_00[3]);
        vfs::add_f32(dir, named("Stage %d Mash Damage Scale", i), &s.unk_10[0]);
        vfs::add_f32(dir, named("Stage %d Mash Reach Scale", i), &s.unk_10[1]);
        vfs::add_f32(dir, named("Stage %d Mashometer Drain", i), &s.unk_10[2]);
        vfs::add_f32(dir, named("Stage %d Mashometer Max", i), &s.unk_10[3]);
        vfs::add_flag(dir, named("Stage %d Allow Mashing", i), &s.unk_20);
        vfs::add_f32(dir, named("Stage %d Tint Red", i), &s.unk_24[0]);
        vfs::add_f32(dir, named("Stage %d Tint Green", i), &s.unk_24[1]);
        vfs::add_f32(dir, named("Stage %d Tint Blue", i), &s.unk_24[2]);
        vfs::add_s16(dir, named("Stage %d Bright Camera Filter", i), &s.unk_30);
        vfs::add_s16(dir, named("Stage %d Dark Camera Filter", i), &s.unk_32);
        vfs::add_s16(dir, named("Stage %d Flash Freq", i), &s.unk_34);
        vfs::add_s16(dir, named("Stage %d Fog Template", i), &s.unk_36);
    }
}

// Medusa's head settings, 0x50e8c8
struct MedusaHeadTuning {
    char head_name[0x18];        // 0x00 "goMewH"
    char joint_name[0x18];       // 0x18 "rWeapIH"
    be<s16> up_angle_degree;     // 0x30
    be<s16> down_angle_degree;   // 0x32
    be<f32> aim_speed;           // 0x34
    be<f32> flash_anim_pos;      // 0x38
    be<f32> anim_rate;           // 0x3c
};
GOWC_SIZE(MedusaHeadTuning, 0x40);

// @gow1 000ed18c  the Medusa's Gaze tweak variables, under /Player/MedusaHead
void medusa_head_vars_init() {
    const char* dir = "/Player/MedusaHead";
    vfs::make_dir(dir);
    auto* tune = reinterpret_cast<MedusaHeadTuning*>(g_0050e8c8);
    vfs::add_string(dir, "HeadName", tune->head_name, 0x18);
    vfs::add_string(dir, "JointName", tune->joint_name, 0x18);
    vfs::add_s16(dir, "Up Angle Degree", &tune->up_angle_degree);
    vfs::add_s16(dir, "Down Angle Degree", &tune->down_angle_degree);
    vfs::add_f32(dir, "Aim Speed", &tune->aim_speed);
    vfs::add_f32(dir, "Flash Anim Pos", &tune->flash_anim_pos);
    vfs::add_f32(dir, "Anim Rate", &tune->anim_rate);
    char name[72];
    auto named = [&](const char* fmt, int i) {
        std::sprintf(name, fmt, i);
        return name;
    };
    for (int i = 0; i < 3; ++i) {
        GazeEffectSettings& s = g_gaze_effects[i];
        vfs::end_group(dir);
        vfs::add_f32(dir, named("Stage %d Distance", i), &s.distance);
        vfs::add_f32(dir, named("Stage %d Cone Top Rad", i), &s.cone_top_radius);
        vfs::add_f32(dir, named("Stage %d Cone Base Rad", i), &s.cone_base_radius);
        vfs::add_f32(dir, named("Stage %d Drain", i), &s.drain);
        vfs::add_u16(dir, named("Stage %d Freeze Factor", i), &s.freeze_factor);
        vfs::add_string(dir, named("Stage %d Effect", i), s.beam_object, 0x18);
        vfs::add_f32(dir, named("Stage %d Flash Distance", i), &s.flash_distance);
        vfs::add_f32(dir, named("Stage %d Flash Cone Top Rad", i), &s.flash_cone_top_radius);
        vfs::add_f32(dir, named("Stage %d Flash Cone Base Rad", i), &s.flash_cone_base_radius);
        vfs::add_f32(dir, named("Stage %d Flash Points", i), &s.flash_points);
        vfs::add_u16(dir, named("Stage %d Flash Freeze Factor", i), &s.flash_freeze_factor);
        vfs::add_flag(dir, named("Stage %d Allow Flash Freeze", i), &s.allow_flash_freeze);
        vfs::add_string(dir, named("Stage %d Flash Effect", i), s.flash_object, 0x18);
        vfs::add_f32(dir, named("Stage %d Nuke Points", i), &s.nuke_points);
        vfs::add_flag(dir, named("Stage %d Allow Nuke", i), &s.allow_nuke);
    }
}

const vfs::TweakTemplateVt k_eye_attack_vt = {gowc::game::game_template_dtor, gowc::game::game_template_destroy, reinterpret_cast<void (*)(::gowc::vfs::TweakTemplate*)>(::gowc::game::template_instance_drop), blockmod_slot_0c,
                                              reinterpret_cast<void (*)(vfs::TweakTemplate*)>(eye_attack_make),
                                              reinterpret_cast<void (*)(gowc::vfs::TweakTemplate*)>(gowc::game::eye_attack_add_dir), reinterpret_cast<void (*)(gowc::vfs::TweakTemplate*)>(gowc::game::game_template_free_instance)};   // @gow1 004d36f8

// @gow1 000ee734  the "EyeAttack" tweak template (an eye beam's settings)
void eye_attack_template_init() {
    auto* t = static_cast<vfs::TweakTemplate*>(mem::pool_alloc(vfs::pool_for(0x3c)));
    vfs::tweak_template_construct(t, "EyeAttack");
    t->vt = &k_eye_attack_vt;
    vfs::template_add_instance_name(t);
    g_00562238 = t;
    static u8 sample[0x60];
    const u8* b = sample;
    auto h = [](const char* n) { return engine::name_hash_cased(n, 0); };
    vfs::template_add_string_nf(t, h("EffectName"), b, b + 0x2e, 0x18);
    vfs::template_add_string_nf(t, h("JointName"), b, b + 0x46, 0x18);
    vfs::template_add_f32(t, h("Cone Degrees"), b, b + 0x14);
    vfs::template_add_f32(t, h("Distance"), b, b + 0x18);
    vfs::template_add_f32(t, h("Lag"), b, b + 0x20);
    vfs::template_add_f32(t, h("ForceRadius"), b, b + 0x1c);
    vfs::template_add_f32(t, h("Length"), b, b + 0x24);
    vfs::template_add_u16(t, h("FreezeFactor"), b, b + 0x28);
    vfs::template_add_u16(t, h("Player Freeze Move"), b, b + 0x2a);
    vfs::template_add_s16(t, h("End Move"), b, b + 0x2c);
}

vfs::TweakTemplate* new_template(const char* name, const vfs::TweakTemplateVt* vt) {
    auto* t = static_cast<vfs::TweakTemplate*>(mem::pool_alloc(vfs::pool_for(0x3c)));
    vfs::tweak_template_construct(t, name);
    t->vt = vt;
    vfs::template_add_instance_name(t);
    return t;
}
u32 h(const char* n) { return engine::name_hash_cased(n, 0); }

const vfs::TweakTemplateVt k_follow_player_vt = {gowc::game::game_template_dtor, gowc::game::game_template_destroy, reinterpret_cast<void (*)(::gowc::vfs::TweakTemplate*)>(::gowc::game::template_instance_drop), blockmod_slot_0c,
                                                 reinterpret_cast<void (*)(gowc::vfs::TweakTemplate*)>(gowc::game::follow_player_make), reinterpret_cast<void (*)(gowc::vfs::TweakTemplate*)>(gowc::game::follow_player_add_dir), reinterpret_cast<void (*)(gowc::vfs::TweakTemplate*)>(gowc::game::game_template_free_instance)};   // @gow1 004d3950

// @gow1 000fa2fc  the "FollowPlayer" tweak template
void follow_player_template_init() {
    vfs::TweakTemplate* t = new_template("FollowPlayer", &k_follow_player_vt);
    g_005624b0 = t;
    static u8 sample[0x50];
    const u8* b = sample;
    vfs::template_add_f32(t, h("Indicator Time"), b, b + 0x14);
    vfs::template_add_s16(t, h("Concussion Index"), b, b + 0x1c);
    vfs::template_add_bits(t, h("Track Target"), b, b + 0x18, 1);
    vfs::template_add_string_nf(t, h("Inicator GO Name"), b, b + 0x1e, 0x18);   // (sic)
    vfs::template_add_string_nf(t, h("Joint Name"), b, b + 0x36, 0x18);
}

// SonicScream instances (vtables 0x4d38c0 / 0x4d3900)
extern const vfs::TemplateInstanceVt k_scream_instance_vt;
// @gow1 0036e7ac
void scream_inst_destruct(vfs::TemplateInstance* i) {
    i->vt = &k_scream_instance_vt;
    vfs::instance_destruct(i);
}
// @gow1 0036e754
void scream_inst_destroy(vfs::TemplateInstance* i) {
    scream_inst_destruct(i);
    magic::scream_free_44(i);
}
const vfs::TemplateInstanceVt k_scream_instance_vt = {scream_inst_destruct, scream_inst_destroy,
    vfs::instance_nothing};   // @gow1 004d38c0
// @gow1 0036e258
void scream_dir_changed(vfs::InstanceDir*) {}
// @gow1 0036f2b0
void scream_dir_destruct(vfs::Object* o) { vfs::instance_dir_destruct(o); }
// @gow1 0036f1d4
void scream_dir_destroy(vfs::Object* o) { vfs::instance_dir_destroy(o); }
const vfs::InstanceDirVt k_scream_dir_vt = {{scream_dir_destruct, scream_dir_destroy, vfs::object_set_name,
    vfs::object_set_hash, vfs::instance_dir_remove_at, vfs::instance_dir_remove, vfs::instance_dir_open,
    vfs::instance_dir_child, vfs::instance_dir_count, vfs::instance_dir_erase_at, vfs::dir_erase_quiet},
    scream_dir_changed};   // @gow1 004d3900

// @gow1 0036e950  slot 0x10: a SonicScream instance (0x44 bytes from the scream's pool) in its directory, with
// its defaults (+0x14 1, +0x18 0.25, +0x1c 3, +0x20 10, +0x24 1, +0x28 0xd0, +0x2a 0)
vfs::TemplateInstance* scream_make(vfs::TweakTemplate* t, const char* path, const char* name, u32 ref_num) {
    mem::heap_push(gowc::vfs::g_vfs.heap.get());
    auto* inst = static_cast<vfs::TemplateInstance*>(magic::scream_alloc_44());
    inst->vt = &k_scream_instance_vt;
    std::memset(inst->_04, 0, sizeof inst->_04);
    inst->dir_block = nullptr;
    inst->dir_pool = nullptr;
    inst->uses = 0;
    u8* p = reinterpret_cast<u8*>(inst);
    auto f = [p](u32 off) -> be<f32>& { return *reinterpret_cast<be<f32>*>(p + off); };
    *reinterpret_cast<be<u16>*>(p + 0x28) = 0xd0;
    f(0x18) = 0.25f;
    f(0x1c) = 3.0f;
    f(0x20) = 10.0f;
    f(0x24) = 1.0f;
    p[0x2a] = 0;
    f(0x14) = 1.0f;
    inst->ref_num = u16(ref_num);
    vfs::instance_dir_create(path, name, t, inst, &k_scream_dir_vt);
    char full[0x80];
    std::snprintf(full, sizeof full, "%s/%s", path, name);
    mem::heap_pop();
    inst->uses = u16(u16(inst->uses) + 1);
    return inst;
}

// @gow1 0036e45c  slot 0x14: an existing instance gets one more use and a directory (values kept)
void scream_add_dir(vfs::TweakTemplate* t, const char* path, const char* name, vfs::TemplateInstance* inst) {
    inst->uses = u16(u16(inst->uses) + 1);
    vfs::instance_dir_create(path, name, t, inst, &k_scream_dir_vt);
    char full[0x80];
    std::snprintf(full, sizeof full, "%s/%s", path, name);
}

const vfs::TweakTemplateVt k_sonic_scream_vt = {gowc::game::game_template_dtor, gowc::game::game_template_destroy, reinterpret_cast<void (*)(::gowc::vfs::TweakTemplate*)>(::gowc::game::template_instance_drop), blockmod_slot_0c,
                                                reinterpret_cast<void (*)(vfs::TweakTemplate*)>(scream_make), reinterpret_cast<void (*)(vfs::TweakTemplate*)>(scream_add_dir), reinterpret_cast<void (*)(gowc::vfs::TweakTemplate*)>(gowc::game::game_template_free_instance)};   // @gow1 004d38d8

// @gow1 000f9d7c  the "SonicScream" tweak template
void sonic_scream_template_init() {
    vfs::TweakTemplate* t = new_template("SonicScream", &k_sonic_scream_vt);
    g_005624b8 = t;
    static u8 sample[0x48];
    const u8* b = sample;
    vfs::template_add_f32(t, h("Distance"), b, b + 0x14);
    vfs::template_add_f32(t, h("Small Radius"), b, b + 0x18);
    vfs::template_add_f32(t, h("Wide Radius"), b, b + 0x1c);
    vfs::template_add_f32(t, h("Mouth Force"), b, b + 0x20);
    vfs::template_add_f32(t, h("Distance Force"), b, b + 0x24);
    vfs::template_add_bits16(t, h("PosX"), b, b + 0x28, 0x02);
    vfs::template_add_bits16(t, h("NegX"), b, b + 0x28, 0x01);
    vfs::template_add_bits16(t, h("PosY"), b, b + 0x28, 0x08);
    vfs::template_add_bits16(t, h("NegY"), b, b + 0x28, 0x04);
    vfs::template_add_bits16(t, h("PosZ"), b, b + 0x28, 0x20);
    vfs::template_add_bits16(t, h("NegZ"), b, b + 0x28, 0x10);
    vfs::template_add_bits16(t, h("Flatten Cone"), b, b + 0x28, 0x40);
    vfs::template_add_bits16(t, h("Flatten Force"), b, b + 0x28, 0x80);
    vfs::template_add_string_nf(t, h("Joint Name"), b, b + 0x2a, 0x18);
}

const vfs::TweakTemplateVt k_spawn_vt = {gowc::game::game_template_dtor, gowc::game::game_template_destroy, reinterpret_cast<void (*)(::gowc::vfs::TweakTemplate*)>(::gowc::game::template_instance_drop), blockmod_slot_0c,
                                         reinterpret_cast<void (*)(gowc::vfs::TweakTemplate*)>(gowc::game::spawn_make), reinterpret_cast<void (*)(gowc::vfs::TweakTemplate*)>(gowc::game::spawn_add_dir), reinterpret_cast<void (*)(gowc::vfs::TweakTemplate*)>(gowc::game::game_template_free_instance)};   // @gow1 004d3860

// @gow1 000fa124  the "Spawn" tweak template
void spawn_template_init() {
    vfs::TweakTemplate* t = new_template("Spawn", &k_spawn_vt);
    g_005624b4 = t;
    static u8 sample[0x48];
    const u8* b = sample;
    vfs::template_add_string_nf(t, h("Entity Name"), b, b + 0x18, 0x18);
    vfs::template_add_string_nf(t, h("Joint Name"), b, b + 0x30, 0x18);
    vfs::template_add_bits(t, h("Find Close Wpt"), b, b + 0x14, 1);
    vfs::template_add_bits(t, h("Turn Toward Target"), b, b + 0x14, 2);
    vfs::template_add_bits(t, h("Inherit Site"), b, b + 0x14, 4);
}

const vfs::TweakTemplateVt k_play_fx_vt = {gowc::game::game_template_dtor, gowc::game::game_template_destroy, reinterpret_cast<void (*)(::gowc::vfs::TweakTemplate*)>(::gowc::game::template_instance_drop), blockmod_slot_0c,
                                           reinterpret_cast<void (*)(vfs::TweakTemplate*)>(play_fx_make),
                                           reinterpret_cast<void (*)(gowc::vfs::TweakTemplate*)>(gowc::game::play_fx_add_dir), reinterpret_cast<void (*)(gowc::vfs::TweakTemplate*)>(gowc::game::game_template_free_instance)};   // @gow1 004d3770

// @gow1 000f2940  the "PlayFX" tweak template (the PS3's sample also holds an empty list at +0x70)
void play_fx_template_init() {
    vfs::TweakTemplate* t = new_template("PlayFX", &k_play_fx_vt);
    g_00562264 = t;
    static u8 sample[0x78];
    const u8* b = sample;
    vfs::template_add_string_nf(t, h("Effect Name"), b, b + 0x3e, 0x18);
    vfs::template_add_string_nf(t, h("Joint Name"), b, b + 0x56, 0x18);
    vfs::template_add_bits16(t, h("Particle Effect"), b, b + 0x3c, 0x001);
    vfs::template_add_bits16(t, h("Looped"), b, b + 0x3c, 0x002);
    vfs::template_add_bits16(t, h("Driven Animation"), b, b + 0x3c, 0x004);
    vfs::template_add_bits16(t, h("Attached"), b, b + 0x3c, 0x008);
    vfs::template_add_bits16(t, h("Leave"), b, b + 0x3c, 0x010);
    vfs::template_add_bits16(t, h("Left Weapon"), b, b + 0x3c, 0x020);
    vfs::template_add_bits16(t, h("Right Weapon"), b, b + 0x3c, 0x040);
    vfs::template_add_bits16(t, h("Remove"), b, b + 0x3c, 0x080);
    vfs::template_add_bits16(t, h("Blood Drop"), b, b + 0x3c, 0x400);
    vfs::template_add_f32(t, h("Scale X"), b, b + 0x14);
    vfs::template_add_f32(t, h("Scale Y"), b, b + 0x18);
    vfs::template_add_f32(t, h("Scale Z"), b, b + 0x1c);
    vfs::template_add_f32(t, h("Scale Num Part"), b, b + 0x38);
    vfs::template_add_f32(t, h("Offset X"), b, b + 0x20);
    vfs::template_add_f32(t, h("Offset Y"), b, b + 0x24);
    vfs::template_add_f32(t, h("Offset Z"), b, b + 0x28);
    vfs::template_add_f32(t, h("Rot X"), b, b + 0x2c);
    vfs::template_add_f32(t, h("Rot Y"), b, b + 0x30);
    vfs::template_add_f32(t, h("Rot Z"), b, b + 0x34);
}

// a Raise the Dead stage ("Stage %d ...")
struct RaiseTheDeadStage {
    be<s32> num_dead_guys;       // 0x00
    be<f32> magic_drain;         // 0x04
    be<f32> max_time;            // 0x08
    be<f32> max_damage;          // 0x0c
    be<f32> damage_per_hit;      // 0x10
    be<f32> max_velocity;        // 0x14
    be<f32> max_reach;           // 0x18
    be<f32> homing_amount;       // 0x1c
};
GOWC_SIZE(RaiseTheDeadStage, 0x20);

// @gow1 000f6f98  the Raise the Dead tweak variables, under /Player/RaiseTheDead
void raise_the_dead_vars_init() {
    const char* dir = "/Player/RaiseTheDead";
    vfs::make_dir(dir);
    vfs::add_s32(dir, "Hit Context", g_0050e908);
    auto* stages = reinterpret_cast<RaiseTheDeadStage*>(g_005622d0);
    char name[72];
    auto named = [&](const char* fmt, int i) {
        std::sprintf(name, fmt, i);
        return name;
    };
    for (int i = 0; i < 3; ++i) {
        RaiseTheDeadStage& s = stages[i];
        vfs::end_group(dir);
        vfs::add_s32(dir, named("Stage %d Num Dead Guys", i), &s.num_dead_guys);
        vfs::add_f32(dir, named("Stage %d Magic Drain", i), &s.magic_drain);
        vfs::add_f32(dir, named("Stage %d Max Time", i), &s.max_time);
        vfs::add_f32(dir, named("Stage %d Max Damage", i), &s.max_damage);
        vfs::add_f32(dir, named("Stage %d Damage Per Hit", i), &s.damage_per_hit);
        vfs::add_f32(dir, named("Stage %d Max Velocity", i), &s.max_velocity);
        vfs::add_f32(dir, named("Stage %d Max Reach", i), &s.max_reach);
        vfs::add_f32(dir, named("Stage %d Homing Amount", i), &s.homing_amount);
    }
}

// a Zeus' Fury ("Thunderbolt") stage ("Stage %d ...")
struct ThunderboltStage {
    be<s32> arrow_emitter;       // 0x00
    be<f32> magic_drain;         // 0x04
    be<f32> playback_speed;      // 0x08
    be<f32> charge_time;         // 0x0c
    be<u32> allow_charging;      // 0x10
    struct Charge {
        be<s32> arrow_emitter;
        be<f32> threshold;
        be<f32> magic_drain;
    } charge[2];                 // 0x14 "Ch1 ...", 0x20 "Ch2 ..."
};
GOWC_SIZE(ThunderboltStage, 0x2c);

// @gow1 000fab54  the Thunderbolt tweak variables, under /Player/Thunderbolt
void thunderbolt_vars_init() {
    const char* dir = "/Player/Thunderbolt";
    vfs::make_dir(dir);
    auto* stages = reinterpret_cast<ThunderboltStage*>(g_005624c8);
    char name[72];
    auto named = [&](const char* fmt, int i) {
        std::sprintf(name, fmt, i);
        return name;
    };
    for (int i = 0; i < 3; ++i) {
        ThunderboltStage& s = stages[i];
        vfs::end_group(dir);
        vfs::add_s32(dir, named("Stage %d Arrow Emitter", i), &s.arrow_emitter);
        vfs::add_f32(dir, named("Stage %d Magic Drain", i), &s.magic_drain);
        vfs::add_f32(dir, named("Stage %d Playback Speed", i), &s.playback_speed);
        vfs::add_f32(dir, named("Stage %d Charge Time", i), &s.charge_time);
        vfs::add_flag(dir, named("Stage %d Allow Charging", i), &s.allow_charging);
        vfs::add_s32(dir, named("Stage %d Ch1 Arrow Emitter", i), &s.charge[0].arrow_emitter);
        vfs::add_f32(dir, named("Stage %d Ch1 Threshold", i), &s.charge[0].threshold);
        vfs::add_f32(dir, named("Stage %d Ch1 Magic Drain", i), &s.charge[0].magic_drain);
        vfs::add_s32(dir, named("Stage %d Ch2 Arrow Emitter", i), &s.charge[1].arrow_emitter);
        vfs::add_f32(dir, named("Stage %d Ch2 Threshold", i), &s.charge[1].threshold);
        vfs::add_f32(dir, named("Stage %d Ch2 Magic Drain", i), &s.charge[1].magic_drain);
    }
}

// @gow1 0008c77c  the BMI boss's tweak variables, under /GlobGame/BMI
void bmi_vars_init() {
    const char* dir = "/GlobGame/BMI";
    vfs::make_dir(dir);
    auto* tune = reinterpret_cast<rope::BmiTuning*>(g_005056ac);   // the BMI boss's settings
    vfs::add_f32(dir, "Camera Target Weight", &tune->camera_target_weight);
    vfs::add_f32(dir, "Camera Target Radius", &tune->camera_target_radius);
    vfs::end_group(dir);
    vfs::add_f32(dir, "Damage Per Vent Stage", &tune->damage_per_vent_stage);
    vfs::add_f32(dir, "Damage Per Armor Stage", &tune->damage_per_armor_stage);
    vfs::add_f32(dir, "No Armor Health Threshold", &tune->no_armor_health_threshold);
    static const char* const k_moves[20] = {
        "Walk Forward", "Leap Back", "Dodge", "Stagger First Time", "Stagger", "Stunned", "Armor Stagger",
        "Armor Stunned", "No Armor Stunned", "Platform Stagger First Time", "Platform Stagger", "Platform Stunned",
        "Platform Armor Stagger", "Platform Armor Stunned", "Platform No Armor Stunned", "Platform Mount",
        "Platform Dismount", "Victory", "Platform Victory", "Retreat"};
    for (int i = 0; i < 20; ++i) vfs::add_s16(dir, k_moves[i], &tune->moves[i]);
    static const char* const k_dists[9] = {"Behind Close Dist", "Close Mid Dist", "Mid Far Dist", "Far Walk Dist",
                                           "Center Angle", "Retreat Dist", "Platform Dist", "Platform Back Dist",
                                           "Platform Center Angle"};
    for (int i = 0; i < 9; ++i) vfs::add_f32(dir, k_dists[i], &tune->dists[i]);

    static const char* const k_ids_a[8] = {"S%d Close Left", "S%d Close Center", "S%d Close Right", "S%d Mid Left",
                                           "S%d Mid Center", "S%d Mid Right", "S%d Far Left", "S%d Far Center"};
    static const char* const k_ids_b[4] = {"S%d Platform Left", "S%d Platform Center", "S%d Platform Right",
                                           "S%d Platform Back"};
    char name[72];
    auto named = [&](const char* fmt, int i) {
        std::sprintf(name, fmt, i);
        return name;
    };
    for (int i = 0; i < 4; ++i) {
        SpringAnimSet& s = g_spring_anim_sets[i];
        vfs::end_group(dir);
        for (int k = 0; k < 8; ++k) vfs::add_s16(dir, named(k_ids_a[k], i), &s.ids_a[k]);
        vfs::add_s16(dir, named("S%d Far Right", i), &s.id_10);
        vfs::add_f32(dir, named("S%d Idle Time", i), &s.weight_14);
        for (int k = 0; k < 4; ++k) vfs::add_s16(dir, named(k_ids_b[k], i), &s.ids_b[k]);
        vfs::add_f32(dir, named("S%d Platform Idle Time", i), &s.weight_20);
    }
}

// @gow1 000f6b38
void scripts_deduct_item_init() {
    berserk_blade_vars_init();
    blockmod_template_init();
    void* frame = engine::current_frame();
    reg(frame, "SCR_DeductItem", magic::scr_deduct_item);
    reg(frame, "SCR_AddItem", magic::scr_add_item);
    reg(frame, "SCR_EnableBerserkBlade", magic::scr_enable_berserk_blade);
    reg(frame, "SCR_DisableBerserkBlade", magic::scr_disable_berserk_blade);
    reg(frame, "SCR_HideBerserkBlade", magic::scr_hide_berserk_blade);
    reg(frame, "SCR_BerserkBladeFX", magic::scr_berserk_blade_fx);
    reg(frame, "SCR_ShowAttachments", magic::scr_show_attachments);
    reg(frame, "SCR_HideAttachments", magic::scr_hide_attachments);
    reg(frame, "SCR_FirstTimeMsg", magic::scr_first_time_msg);
    reg(frame, "SCR_FlashSprite", magic::scr_flash_sprite);
    reg(frame, "SCR_Commend", magic::scr_commend);
    reg(frame, "SCR_ClearRadius", magic::scr_clear_radius);
    reg(frame, "SCR_DetachFromWall", magic::scr_detach_from_wall);
}

// @gow1 000e0a90
void scripts_archer_shoot_init() {
    void* frame = engine::current_frame();
    reg(frame, "SCR_ArcherShoot", foe::scr_archer_shoot);
}

// @gow1 000e1c24
void scripts_teleport_init() {
    void* frame = engine::current_frame();
    reg(frame, "SCR_Teleport", foe::scr_teleport);
    regen_bar_template_init();
    reg(frame, "SCR_RegenHealthBar", foe::scr_regen_health_bar);
}

// @gow1 000e26b8
void scripts_balance_meter_init() {
    void* frame = engine::current_frame();
    reg(frame, "SCR_BalanceMeter", foe::scr_balance_meter);
    reg(frame, "SCR_BalanceMeterRight", foe::scr_balance_meter_right);
}

// @gow1 000e3d1c
void scripts_grow_timer_init() {
    void* frame = engine::current_frame();
    grow_char_template_init();
    reg(frame, "SCR_GrowTimer", foe::scr_grow_timer);
}

// @gow1 000e6e30
void scripts_concussion_burst_init() {
    void* frame = engine::current_frame();
    concussion_template_init();
    reg(frame, "SCR_ConcussionBurst", foe::scr_concussion_burst);
}

// @gow1 000e88e4
void scripts_reset_hud_init() {
    void* frame = engine::current_frame();
    reg(frame, "SCR_ResetHUD", foe::scr_reset_hud);
    repeat_press_template_init();
    reg(frame, "SCR_RepeatPress", foe::scr_repeat_press);
    timed_press_template_init();
    reg(frame, "SCR_TimedPress", foe::scr_timed_press);
}

// @gow1 000e9250
void scripts_sub_track_init() {
    void* frame = engine::current_frame();
    sub_track_template_init();
    reg(frame, "SCR_SubTrack", foe::scr_sub_track);
}

// @gow1 000eaa14
void scripts_lightning_init() {
    lightning_vars_init();
    void* frame = engine::current_frame();
    reg(frame, "SCR_Lightning", magic::scr_lightning);
}

// @gow1 000ee9d4
void scripts_show_medusa_head_init() {
    void* frame = engine::current_frame();
    medusa_head_vars_init();
    reg(frame, "SCR_ShowMedusaHead", magic::scr_medusa_head);
    reg(frame, "SCR_MedusaHead", magic::scr_medusa_gaze);
    reg(frame, "SCR_FlashMedusaHead", magic::scr_medusa_flash);
    reg(frame, "SCR_AimMedusaHead", magic::scr_medusa_aim_head);
    reg(frame, "SCR_TriggerMedusaHead", magic::scr_medusa_aim);
    reg(frame, "SCR_MedusaNuke", magic::scr_medusa_nuke);
    eye_attack_template_init();
    reg(frame, "SCR_EyeBeamOn", magic::scr_eye_beam_on);
    reg(frame, "SCR_EyeBeamOff", magic::scr_eye_beam_off);
}

// @gow1 000f2278
void scripts_explode_death_init() {
    void* frame = engine::current_frame();
    reg(frame, "SCR_ExplodeDeath", magic::scr_explode_death);
}

// @gow1 000fa4e8
void scripts_follow_player_init() {
    void* frame = engine::current_frame();
    follow_player_template_init();
    reg(frame, "SCR_FollowPlayer", magic::scr_follow_player);
    sonic_scream_template_init();
    reg(frame, "SCR_SonicScream", magic::scr_sonic_scream);
    spawn_template_init();
    reg(frame, "SCR_Spawn", magic::scr_spawn);
}

// @gow1 000f2e44
void scripts_play_effect_init() {
    void* frame = engine::current_frame();
    play_fx_template_init();
    reg(frame, "SCR_PlayEffect", magic::scr_play_effect);
    reg(frame, "SCR_SendBreakEvent", magic::scr_send_break_event);
    reg(frame, "SCR_SwitchNavBanks", magic::scr_switch_nav_banks);
}

// @gow1 000f7200
void scripts_raise_the_dead_init() {
    raise_the_dead_vars_init();
    void* frame = engine::current_frame();
    reg(frame, "SCR_RaiseTheDead", magic::scr_raise_the_dead);
}

// @gow1 000fae58
void scripts_show_thunderbolt_init() {
    thunderbolt_vars_init();
    void* frame = engine::current_frame();
    reg(frame, "SCR_ShowThunderbolt", magic::scr_show_thunderbolt);
    reg(frame, "SCR_ChargeThunderbolt", magic::scr_charge_thunderbolt);
    reg(frame, "SCR_ThrowThunderbolt", magic::scr_throw_thunderbolt);
    reg(frame, "SCR_TriggerThunderbolt", magic::scr_trigger_thunderbolt);
    reg(frame, "SCR_PlaybackThunderbolt", magic::scr_playback_thunderbolt);
}

// @gow1 000fc120
void scripts_turn_to_rock_init() {
    void* frame = engine::current_frame();
    reg(frame, "SCR_TurnToRock", magic::scr_turn_to_rock);
    reg(frame, "SCR_UnFreeze", magic::scr_un_freeze);
}

// @gow1 0008cde8
void scripts_bmiturn_off_vents_init() {
    bmi_vars_init();
    void* frame = engine::current_frame();
    reg(frame, "SCR_BMITurnOffVents", rope::scr_bmi_turn_off_vents);
    reg(frame, "SCR_BMIOnPlatform", rope::scr_bmi_on_platform);
    reg(frame, "SCR_BMIBrokenPieces", rope::scr_bmi_broken_pieces);
    reg(frame, "SCR_BMINoDodge", rope::scr_bmi_no_dodge);
    reg(frame, "SCR_GlowEnemyMeter", rope::scr_glow_enemy_meter);
}


}  // namespace

// @gow1 000563e8  the camera and AI tweaks under the BAR directory
void bar_tweak_vars(const char* dir) {
    vfs::add_flag(dir, "pause AI", g_005050a0);
    vfs::add_f32(dir, "Camera Target Weight", g_005050a4);
    vfs::add_f32(dir, "Camera Target Radius", g_005050a8);
    vfs::end_group(dir);
    vfs::add_flag(dir, "f line symetrical", orb_tuning(0x40));
    vfs::add_f32(dir, "f line angle", g_005050ac);
    vfs::add_f32(dir, "f line weight", orb_tuning(0x44));
    vfs::add_f32(dir, "seperating min", orb_tuning(0x48));
    vfs::add_f32(dir, "seperating max", g_005050b0);
    vfs::add_f32(dir, "seperating weight", g_005050b4);
    vfs::add_flag(dir, "obscured symetrical", orb_tuning(0x4c));
    vfs::add_f32(dir, "obscured weight", g_005050b8);
    vfs::add_f32(dir, "dolly rot angle", g_005050bc);
    vfs::add_f32(dir, "dolly rot limit", g_005050c0);
    vfs::add_f32(dir, "dolly rot weight", orb_tuning(0x50));
    vfs::add_f32(dir, "distance min", g_005050c4);
    vfs::add_f32(dir, "distance min weight", g_005050c8);
    vfs::add_f32(dir, "inside rim min", g_005050cc);
    vfs::add_f32(dir, "inside rim weight", g_005050d0);
    vfs::end_group(dir);
    vfs::add_f32(dir, "horizontal max", g_005050d4);
    vfs::add_f32(dir, "horizontal weight", g_005050d8);
    vfs::add_f32(dir, "vertical max", g_005050dc);
    vfs::add_f32(dir, "vertical weight", g_005050e0);
    vfs::add_f32(dir, "minimum dist", g_005050e4);
    vfs::add_f32(dir, "minimum dist weight", g_005050e8);
    vfs::add_f32(dir, "maximum dist", g_005050ec);
    vfs::add_f32(dir, "maximum dist weight", g_005050f0);
    vfs::add_f32(dir, "slope weight", g_005050f4);
    vfs::end_group(dir);
    vfs::add_f32(dir, "bay floor", g_005050f8);
    vfs::add_f32(dir, "bowl base", g_005050fc);
    vfs::add_f32(dir, "bowl centre x", orb_tuning(0x54));
    vfs::add_f32(dir, "bowl centre z", g_00505100);
    vfs::add_f32(dir, "bowl radius", g_0050509c);
    vfs::add_f32(dir, "bowl slope", g_00505098);
    vfs::add_f32(dir, "bowl h delta", g_00505094);
    vfs::end_group(dir);
    vfs::add_f32(dir, "max rail speed", g_0050508c);
    vfs::add_f32(dir, "boom speed in", g_00505104);
    vfs::add_f32(dir, "boom speed out", g_00505108);
    vfs::end_group(dir);
    vfs::add_f32(dir, "static_friction", orb_tuning(0x64));
    vfs::add_f32(dir, "dynamic_friction", orb_tuning(0x68));
    vfs::add_f32(dir, "weight_1", orb_tuning(0x7c));
    vfs::add_f32(dir, "weight_2", orb_tuning(0x80));
    vfs::add_f32(dir, "mass", orb_tuning(0x84));
    vfs::end_group(dir);
    vfs::add_f32(dir, "soft_clamp_width", g_00505088);
}

// @gow1 0008b580  @gow1 0008b5e0  the BAR (button-mash meter) tweaks (0x8b5e0: a jump to it)
void bar_vars_init() {
    vfs::make_dir("/GlobGame/BAR");
    vfs::add_s16("/GlobGame/BAR", "Player Soldier Tweaks", g_005056a8);
    vfs::end_group("/GlobGame/BAR");
    bar_tweak_vars("/GlobGame/BAR");
}

// @gow1 000106ac
void script_commands_init() {
    scripts_deduct_item_init();
    scripts_archer_shoot_init();
    scripts_teleport_init();
    scripts_balance_meter_init();
    scripts_grow_timer_init();
    scripts_concussion_burst_init();
    scripts_reset_hud_init();
    scripts_sub_track_init();
    scripts_lightning_init();
    scripts_show_medusa_head_init();
    scripts_explode_death_init();
    scripts_follow_player_init();
    scripts_play_effect_init();
    scripts_raise_the_dead_init();
    scripts_show_thunderbolt_init();
    scripts_turn_to_rock_init();
    scripts_bmiturn_off_vents_init();
    bar_vars_init();
}

}  // namespace gowc::game
