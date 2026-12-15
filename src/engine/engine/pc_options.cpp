// SuperMedo God of War Collection PC - the PC settings rows of both games' Options menus (PC code, no PS3
// counterpart). The rows the PS3 hid (Progressive Scan, Sound Mode, Vibration; GOW1 also Soften) are shown again,
// Full Screen / Full Frame (WideScreen, always full on PC) becomes VSync, and their actions read and write "PS2_PC_*" variables instead of the PS2 ones (GOW1: src/gow1/engine/flash_movie.cpp,
// GOW2: src/gow2/engine/flp_load2.cpp). The games' "PS2_" sources answer those names here, from the PC settings
// (platform/settings.h, saved in settings.ini), so the games' own option words are never touched.
#include "gow1/engine/flash_player.h"
#include "platform/pc_menu.h"
#include "platform/settings.h"

#include <cmath>
#include <cstring>
#include <unordered_map>

namespace gowc::engine {

namespace {
be<u32> g_words[platform::settings::kKeyCount];   // the values handed to the movies (big-endian ints)
double g_frame_frac = 0.0;                         // PC unlocked frame rate: game time against video frames
s32 g_frame_offset = 0;
std::unordered_map<const void*, s32> g_flash_offset;   // each Flash player's g_frame_offset when it started
}

// PC: with an unlocked frame rate the Flash movies (menus, HUD) pick their frame by game time in 60 Hz frames instead
// of the video frames counted since they started, so they keep their speed (they are still updated and drawn every
// frame). Called with each frame's step; nothing changes at 60 FPS.
void pc_frame_step(f32 step) {
    if (!platform::settings::fps_unlocked()) return;
    g_frame_frac += double(step) * 60.0 - 1.0;
    const double whole = std::floor(g_frame_frac);
    g_frame_offset += s32(whole);
    g_frame_frac -= whole;
}

// PC (issue #26): the 60 Hz frames a frame steps at the PS3's frame rate (frame_timing_update / GOW2's
// frame_timing_update2: `frames`, already at least `least`, the 60 Hz frames of the rate; `percent`, the frame's real
// length in percent of a 60 Hz frame). On the PS3 the vblank made a frame at least 1/60 s long, so the step (1/60 s,
// or the frame's length when it was late) never gave the game more time than had passed. A PC's timer starts a frame
// a little early or late, a few percent either way: an early frame still stepped 1/60 s and a late one its whole
// length, so the game clock ran ahead of the wall clock and of the sound (0.5% here at 60 FPS, more on a busier PC)
// and a scene's speech and music ran on into the next scene. What a frame was given beyond its length is now taken
// off the next longer frames (never below `least`): the game keeps time with the clock, as on the PS3.
f32 pc_even_frames(f32 frames, f32 percent, f32 least) {
    static f32 ahead = 0.0f;   // 60 Hz frames stepped beyond the frames' real lengths
    if (platform::settings::fps_unlocked()) {   // (the unlocked step is the frame's length already)
        ahead = 0.0f;
        return frames;
    }
    const f32 real = percent < 400.0f ? percent / 100.0f : 4.0f;
    if (frames > least) frames = std::fmax(least, frames - ahead);
    ahead = std::fmin(std::fmax(ahead + frames - real, 0.0f), 1.0f);
    return frames;
}

// a Flash player started (its video frame count is 0)
void pc_flash_start(const void* player) { g_flash_offset[player] = g_frame_offset; }

// the 60 Hz frames of game time in the player's `ticks` video frames (see pc_frame_step)
s32 pc_flash_ticks(const void* player, s32 ticks) {
    const auto it = g_flash_offset.find(player);
    return it == g_flash_offset.end() ? ticks : ticks + g_frame_offset - it->second;
}

// the "PS2_" source's read of a PC variable: true (an int) when `name` is one
bool pc_option_get(const char* name, u32* type, const void** val) {
    const int k = platform::settings::menu_var(name);
    if (k < 0) return false;
    const auto key = platform::settings::Key(k);
    g_words[k] = u32(platform::settings::menu_value(key, platform::settings::get(key)));
    *type = 7;
    *val = &g_words[k];
    return true;
}

// the "PS2_" source's write of a PC variable: the setting taken (applied and saved)
bool pc_option_set(const char* name, u32 type, const void* val) {
    // PC feature: the Options lists' "PC Settings" row (GOW1 flash_movie.cpp, GOW2 flp_load2.cpp) sets
    // PS2_PC_Controls: the PC Settings screen opens over the menu (pc_menu keeps the game's pad idle while it is up)
    if (std::strcmp(name, "PC_Controls") == 0) {
        platform::pc_menu::open(platform::pc_menu::kSettings);
        return true;
    }
    const int k = platform::settings::menu_var(name);
    if (k < 0) return false;
    const auto key = platform::settings::Key(k);
    platform::settings::set(key, platform::settings::from_menu(key, value_int(type, val)));
    return true;
}

}  // namespace gowc::engine
