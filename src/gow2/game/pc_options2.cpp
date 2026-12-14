// SuperMedo God of War Collection PC - GOW2's Options rows relabelled for PC settings (PC code, no PS3
// counterpart; see src/engine/engine/pc_options.cpp and flp_load2.cpp's FLP_ShellA / FLP_HUDA PC patches).
//   Full Frame       -> "VSync:"          On / Off (the game's Full Frame is always on, PC)
//   Progressive Scan -> "Anti-Aliasing:"  On / Off
//   Sound Mode       -> "Resolution:"     720p / 1440p / 4K (the render resolution)
//   Vibration        -> "Unlock FPS:"     On / Off
//   (new row)        -> "Controls"        opens the PC controls screen
// and the Controller Display's right-stick labels with the Modern right stick (settings.ini StickLayout, PC feature,
// platform/pc_camera.h): "Roll/Evade" -> "Camera", "Block" -> "Block/Roll" (the screen's own spacing); the screen asks for them every frame it
// is up, which tells pc_camera so (its toggles: d-pad and Square)
#include "gowc/types.h"
#include "platform/pc_camera.h"
#include "platform/settings.h"

namespace gowc::game {

// a relabelled message (the rows' labels and Sound Mode's values, frames 0 / 1 / 2 of SoundMode/Opt), or null
const char* pc_option_text2(s32 id, s32 idx) {
    if (idx != 0) return nullptr;
    switch (id) {
    case 4159: return "VSync:";
    case 4158: return "Anti-Aliasing:";
    case 4151: return "Resolution:";
    case 4154: return "720p";
    case 4152: return "1440p";
    case 4153: return "4K";
    case 4160: return "Unlock FPS:";
    case 49001: return "Controls";   // PC: the Controls row's label, not a game message (flp_load2.cpp)
    case 4203:   // the Controller Display: "Roll/Evade" (the right stick)
        platform::pc_camera::note_controller_screen();
        return platform::settings::get(platform::settings::kStickLayout) ? "Camera" : nullptr;
    case 4201:   // "Block" (L1)
        return platform::settings::get(platform::settings::kStickLayout) ? "Block/Roll" : nullptr;
    default: return nullptr;
    }
}

}  // namespace gowc::game
