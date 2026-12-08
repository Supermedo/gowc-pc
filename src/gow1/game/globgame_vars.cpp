// SuperMedo God of War Collection PC - decompiled GOW1: the "/GlobGame" tweak variables: gravity, the
// walkable slope, the difficulty and its per-difficulty damage multipliers (0x539bec).
#include "gow1/core/trig.h"
#include "gow1/vfs/variables.h"

extern const gowc::bep<const char> g_difficulty_names[5];   // its names (save_flow.cpp 0x52beec)
extern "C" {
extern gowc::u8 g_00539bec[0x4c];
extern gowc::u8 g_00505050[0x10];   // the difficulty
extern gowc::u8 g_0050511c[4];      // the unfreeze speed (u16)
extern gowc::u8 g_00505710[8];      // thing on a spring factors
}

namespace gowc::game {

namespace {

be<f32>* f(u32 off) { return reinterpret_cast<be<f32>*>(g_00539bec + off); }

// @gow1 000399c4  a difficulty's multipliers (3 floats)
void difficulty_vars(const char* dir, be<f32>* d) {
    vfs::make_dir(dir);
    vfs::add_f32(dir, "Damage Mult", &d[0]);
    vfs::add_f32(dir, "AI Damage Mult", &d[1]);
    vfs::add_f32(dir, "AI Recovery Time Mult", &d[2]);
    d[2] = 1.0f;
    d[0] = 1.0f;
    d[1] = 1.0f;
}

// @gow1 00060190
void unfreeze_vars(const char* dir) { vfs::add_u16(dir, "Unfreeze Speed", g_0050511c); }

// @gow1 00099dc0
void spring_vars() {
    vfs::add_f32("/GlobGame", "Thing On A Spring Factor 1", g_00505710);
    vfs::add_f32("/GlobGame", "Thing On A Spring Factor 2", g_00505710 + 4);
}

}  // namespace

// @gow1 00039ac4
void globgame_vars_init() {
    static const char kDir[] = "/GlobGame";
    vfs::make_group(kDir);
    vfs::add_f32(kDir, "Gravity", f(0xc));
    vfs::add_f32(kDir, "Walkable Slope Angle", f(0x10));
    vfs::add_f32(kDir, "Circle Sound Delay", f(0x14));
    vfs::end_group(kDir);
    vfs::add_choice(kDir, "Difficulty", g_00505050, g_difficulty_names, 0);
    difficulty_vars("/GlobGame/Easy", f(0x18));
    difficulty_vars("/GlobGame/Normal", f(0x24));
    difficulty_vars("/GlobGame/Hard", f(0x30));
    difficulty_vars("/GlobGame/Impossible", f(0x3c));
    vfs::end_group(kDir);
    *f(0x10) = 60.0f;
    *f(0xc) = 50.0f;
    const f32 c = math::sin_cos(1.0471973f, 1);   // cos 60 degrees
    *f(0x14) = 0.2f;
    *f(0x48) = c;
    unfreeze_vars(kDir);
    spring_vars();
}

}  // namespace gowc::game
