// SuperMedo God of War Collection PC - GOW2's Options rows relabelled for PC settings (PC code, no PS3
// counterpart; see src/engine/engine/pc_options.cpp and flp_load2.cpp's FLP_ShellA / FLP_HUDA PC patches).
//   Full Frame       -> "VSync:"          On / Off (the game's Full Frame is always on, PC)
//   Progressive Scan -> "Anti-Aliasing:"  On / Off
//   Sound Mode       -> "Resolution:"     720p / 1440p / 4K (the render resolution)
//   Vibration        -> "Unlock FPS:"     On / Off
//   (new row)        -> "Controls"        opens the PC controls screen
// and the Controller Display's labels the controller presets change (settings.ini ControlPreset, PC feature,
// platform/pc_camera.h: "Camera", "Block/Roll" in the screen's own spacing, "Pause" / "Menus" swapped, ...)
#include "gowc/types.h"
#include "platform/pc_camera.h"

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
    // the Controller Display's labels the controller presets change (platform/pc_camera.h); "Roll/Evade" (the right
    // stick) is asked for every frame the screen is up, which tells pc_camera so
    case 4203:
        platform::pc_camera::note_controller_screen();
        return platform::pc_camera::diagram_label(platform::pc_camera::kLabelRightStick, true);
    case 4209: return platform::pc_camera::diagram_label(platform::pc_camera::kLabelLeftStick, true);   // "Walk / Run"
    case 4201: return platform::pc_camera::diagram_label(platform::pc_camera::kLabelL1, true);          // "Block"
    case 4005: return platform::pc_camera::diagram_label(platform::pc_camera::kLabelSelect, true);      // "Pause"
    case 4202: return platform::pc_camera::diagram_label(platform::pc_camera::kLabelStart, true);       // "Menus"
    default: return nullptr;
    }
}

}  // namespace gowc::game
