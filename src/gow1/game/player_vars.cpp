// SuperMedo God of War Collection PC - decompiled GOW1: the "/Player" tweak variables over the player's stats
// (PlayerStatsTweaks, 0x53a710): hit points and magic per level, per weapon level and costume settings,
// god mode, low health, bonus milestones, reticle tints, the blades' rope and the control tween.
#include <cstdio>
#include <initializer_list>

#include "gow1/vfs/variables.h"

extern "C" {
extern gowc::u8 g_0050e84c[0x28];      // the blades' rope
extern gowc::u8 g_00505120[0xc];       // the control tween
}

namespace gowc::game {

struct PlayerStatsTweaks;
extern PlayerStatsTweaks g_player_stats_tweaks;   // effects_misc.cpp 0x53a710

// @gow1 0007149c
void player_levels_changed(vfs::Var*) {
    *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(&g_player_stats_tweaks) + 0x38c) = 1;
}

namespace {

using vfs::add_f32;

template <class T = f32>
be<T>* field(u8* base, u32 off) { return reinterpret_cast<be<T>*>(base + off); }

// @gow1 0007436c  a weapon level (0x48 bytes)
void weapon_level_vars(const char* dir, u8* w) {
    vfs::make_dir(dir);
    auto f = [w](u32 i) { return field(w, i * 4); };
    for (u32 i : {0u, 1u, 2u, 3u}) *f(i) = 1.0f;
    *field<u32>(w, 0x38) = 0;
    *field<u32>(w, 0x34) = 0;
    *f(0xf) = 5.5f;
    *f(0x10) = 3.0f;
    *f(0x11) = 0.5f;
    *f(0xc) = 1.0f;
    *f(8) = 0.5f;
    *f(9) = 0.6f;
    *f(10) = 0.75f;
    *f(0xb) = 1.0f;
    *f(7) = 1.0f;
    *f(4) = 1.0f;
    *f(5) = 1.0f;
    *f(6) = 1.0f;
    add_f32(dir, "Dmg Mult", f(0xc));
    add_f32(dir, "Trail Tint R", f(0));
    add_f32(dir, "Trail Tint G", f(1));
    add_f32(dir, "Trail Tint B", f(2));
    add_f32(dir, "Trail Tint A", f(3));
    vfs::end_group(dir);
    vfs::add_flag(dir, "Allow God Mode", f(0xd));
    vfs::add_flag(dir, "Allow God Mode Inf Magic", f(0xe));
    add_f32(dir, "God Mode Meter Drain", f(0xf));
    add_f32(dir, "God Mode Dmg Mult", f(0x10));
    add_f32(dir, "God Mode Enmy Dmg Mult", f(0x11));
    add_f32(dir, "God Mode Tint R", f(8));
    add_f32(dir, "God Mode Tint G", f(9));
    add_f32(dir, "God Mode Tint B", f(10));
    add_f32(dir, "God Mode Trail Tint R", f(4));
    add_f32(dir, "God Mode Trail Tint G", f(5));
    add_f32(dir, "God Mode Trail Tint B", f(6));
    add_f32(dir, "God Mode Trail Tint A", f(7));
}

// @gow1 0007421c  a costume (0x20 bytes)
void costume_vars(const char* dir, u8* c) {
    vfs::make_dir(dir);
    auto f = [c](u32 i) { return field(c, i * 4); };
    *f(7) = 0.7f;
    *field<u32>(c, 8) = 0;
    *f(5) = 1.0f;
    *f(0) = 1.0f;
    *f(1) = 1.0f;
    *f(3) = 1.0f;
    *f(4) = 1.0f;
    *f(6) = 0.7f;
    add_f32(dir, "Damage Mult", f(0));
    add_f32(dir, "AI Damage Mult", f(1));
    vfs::end_group(dir);
    vfs::add_flag(dir, "Infinite Magic", f(2));
    vfs::end_group(dir);
    add_f32(dir, "Health Orb Mult", f(3));
    add_f32(dir, "Magic Orb Mult", f(4));
    add_f32(dir, "Weapon Orb Mult", f(5));
    vfs::end_group(dir);
    add_f32(dir, "Weapon Length", f(6));
    add_f32(dir, "God Mode Weapon Length", f(7));
}

// @gow1 000740d8  20 hit-count milestones (50, 100, ...) and the bonus template each gives
void bonus_vars(u8* p, const char* dir) {
    *field<s16>(p, 0x368) = 10;
    for (s16 i = 0; i < 20; ++i) {
        *field<s16>(p, 0x318 + i * 4) = s16(0x32 * (i + 1));
        *field<s16>(p, 0x31a + i * 4) = i;
    }
    vfs::make_dir(dir);
    vfs::add_s16(dir, "Threshold", field<s16>(p, 0x368));
    char name[0x40];
    for (int i = 0; i < 20; ++i) {
        vfs::end_group(dir);
        std::sprintf(name, "Milestone %d Hits", i);
        vfs::add_s16(dir, name, field<s16>(p, 0x318 + i * 4));
        std::sprintf(name, "Template %d", i);
        vfs::add_s16(dir, name, field<s16>(p, 0x31a + i * 4));
    }
}

// @gow1 00073fb4  the reticle's tints (two more words are set but not exposed)
void reticle_vars(u8* p, const char* dir) {
    *field(p, 0x370) = 0.2f;
    *field(p, 0x378) = 1.0f;
    *field(p, 0x36c) = 0.2f;
    *field(p, 0x374) = 0.4f;
    *field(p, 0x388) = 1.0f;
    *field(p, 0x37c) = 0.4f;
    *field(p, 0x384) = 0.15f;
    *field(p, 0x380) = 0.15f;
    vfs::make_dir(dir);
    add_f32(dir, "Valid Tint R", field(p, 0x36c));
    add_f32(dir, "Valid Tint G", field(p, 0x370));
    add_f32(dir, "Valid Tint B", field(p, 0x374));
    vfs::end_group(dir);
    add_f32(dir, "Invalid Tint R", field(p, 0x37c));
    add_f32(dir, "Invalid Tint G", field(p, 0x380));
    add_f32(dir, "Invalid Tint B", field(p, 0x384));
}

// @gow1 0007b8cc
void control_tween_vars(const char* dir) {
    vfs::end_group(dir);
    u8* t = g_00505120;
    add_f32(dir, "Control Tween Safety", field(t, 4));
    add_f32(dir, "Control Tween Speed", field(t, 8));
    add_f32(dir, "Control Tween Threshold", field(t, 0));
}

}  // namespace

// @gow1 00075918
void player_vars_init(void* stats) {
    static const char kDir[] = "/Player";
    auto* p = static_cast<u8*>(stats);
    vfs::make_group(kDir);
    static const char* const kLevels[] = {
        "Max Hit Points Level 0", "Max Hit Points Level 1", "Max Hit Points Level 2", "Max Hit Points Level 3",
        "Max Hit Points Level 4", "Max Magic Level 0",      "Max Magic Level 1",      "Max Magic Level 2",
        "Max Magic Level 3",      "Max Magic Level 4",      "Max Magic Level 5"};
    for (u32 i = 0; i < 11; ++i) vfs::set_handler(add_f32(kDir, kLevels[i], field(p, i * 4)), player_levels_changed);
    add_f32(kDir, "Targeting Range", field(p, 0x2c));
    add_f32(kDir, "Manual Targeting Range", field(p, 0x30));
    vfs::add_u32(kDir, "Deaths Before Easy Offer", field<u32>(p, 0x40));
    vfs::add_u32(kDir, "Shards Per Meter Level", field<u32>(p, 0x44));
    add_f32(kDir, "Death Menu Time", field(p, 0x34));
    add_f32(kDir, "Hit Counter Reset Time", field(p, 0x38));
    add_f32(kDir, "Meter Bar Hold Time", field(p, 0x3c));
    add_f32(kDir, "Wiggle Meter Drain", field(p, 0x4c));
    vfs::add_u16(kDir, "Frozen Invulnerable Time", field<u16>(p, 0x390));
    add_f32(kDir, "Statue Vertical Break Speed", field(p, 0x50));
    vfs::set_handler(vfs::add_s32(kDir, "Soldier Tweaks", field<s32>(p, 0x48)), player_levels_changed);
    vfs::end_group(kDir);

    char path[0x40];
    vfs::end_group(kDir);
    for (int i = 0; i < 6; ++i) {
        std::sprintf(path, "%s/Weapon Level %d", kDir, i);
        weapon_level_vars(path, p + 0x54 + i * 0x48);
    }
    vfs::end_group(kDir);
    for (int i = 0; i < 6; ++i) {
        std::sprintf(path, "%s/Costume %d", kDir, i);
        costume_vars(path, p + 0x204 + i * 0x20);
    }
    vfs::end_group(kDir);

    add_f32(kDir, "God Mode On Threshold", field(p, 0x2c4));
    add_f32(kDir, "God Mode Off Threshold", field(p, 0x2c8));
    vfs::add_string(kDir, "God Mode Loop Name", reinterpret_cast<char*>(p + 0x2cc), 0x18);
    vfs::add_string(kDir, "God Mode End Name", reinterpret_cast<char*>(p + 0x2e4), 0x18);
    add_f32(kDir, "God Mode End Threshold", field(p, 0x2fc));
    vfs::end_group(kDir);
    add_f32(kDir, "Low Health Threshold", field(p, 0x300));
    add_f32(kDir, "Low Health Min Freq", field(p, 0x304));
    add_f32(kDir, "Low Health Min Volume", field(p, 0x308));
    add_f32(kDir, "Low Health Max Freq", field(p, 0x30c));
    add_f32(kDir, "Low Health Death Freq", field(p, 0x310));
    add_f32(kDir, "Low Health Death Timer", field(p, 0x314));
    vfs::end_group(kDir);

    char bonus[0x40];
    std::sprintf(bonus, "%s/Bonus", kDir);
    bonus_vars(p, bonus);
    vfs::end_group(kDir);
    char reticle[0x40];
    std::sprintf(reticle, "%s/Reticle", kDir);
    reticle_vars(p, reticle);
    vfs::end_group(kDir);

    u8* r = g_0050e84c;
    add_f32(kDir, "Blade Damping", field(r, 0x18));
    add_f32(kDir, "Blade Scale On Back", field(r, 0x10));
    add_f32(kDir, "Blade Scale In Hand", field(r, 0x14));
    add_f32(kDir, "Blade Scale Out Hand", field(r, 0x1c));
    add_f32(kDir, "Blade Collision Tolerance", field(r, 0x20));
    add_f32(kDir, "Segment Length", field(r, 0xc));
    add_f32(kDir, "Link Diameter", field(r, 0));
    add_f32(kDir, "Glow Diameter", field(r, 4));
    add_f32(kDir, "Shadow Diameter", field(r, 8));
    vfs::end_group(kDir);
    vfs::Var* aim = add_f32(kDir, "Auto Aim Damping", field(r, 0x24));
    aim->kind = u32(aim->kind) | 0x8000000;
    control_tween_vars(kDir);
    vfs::end_group(kDir);
    vfs::end_group(kDir);
}

}  // namespace gowc::game
