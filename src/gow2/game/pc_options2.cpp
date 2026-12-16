// SuperMedo God of War Collection PC - GOW2's Options rows relabelled for PC settings (PC code, no PS3
// counterpart; see src/engine/engine/pc_options.cpp and flp_load2.cpp's FLP_ShellA / FLP_HUDA PC patches).
//   Full Frame       -> "VSync:"          On / Off (the game's Full Frame is always on, PC)
//   Progressive Scan -> "Anti-Aliasing:"  On / Off
//   Sound Mode       -> "Resolution:"     720p / 1080p / 1440p / 4K (the render resolution; issue #85)
//   Vibration        -> "Unlock FPS:"     On / Off
//   (new row)        -> "Controls"        opens the PC controls screen
// and the Controller Display's labels the controller presets change (settings.ini ControlPreset, PC feature,
// platform/pc_camera.h: "Camera", "Block/Roll" in the screen's own spacing, "Pause" / "Menus" swapped, ...)
#include "gowc/types.h"
#include "platform/pc_camera.h"

#include <string>
#include <unordered_map>

namespace gowc::engine {
const char* pc_res_label(s32 frame);   // engine/pc_options.cpp (issue #85: the Resolution row's labels)
}

namespace gowc::game {

namespace {
// (the Controller Display) a label the preset changed, highlighted: the text in style 1 ("[*1]", the game's red)
const char* highlighted(const char* t) {
    if (!t) return nullptr;
    static std::unordered_map<const char*, std::string> kept;   // (by the label's literal: the text stays valid)
    std::string& s = kept[t];
    if (s.empty()) s = std::string("[*1]") + t;
    return s.c_str();
}
}  // namespace

// a relabelled message (the rows' labels and Sound Mode's values, frames 0 / 1 / 2 of SoundMode/Opt), or null
const char* pc_option_text2(s32 id, s32 idx) {
    if (idx != 0) return nullptr;
    switch (id) {
    case 4159: return "VSync:";
    case 4158: return "Anti-Aliasing:";
    case 4151: return "Resolution:";
    // (issue #85) Sound Mode's frames 0 / 1 / 2 (Mono 4154, Stereo 4152, Surround 4153): the resolution each stands
    // for now (engine/pc_options.cpp; 720p / 1440p / 4K until 1080p is used)
    case 4154: return engine::pc_res_label(0);
    case 4152: return engine::pc_res_label(1);
    case 4153: return engine::pc_res_label(2);
    case 4160: return "Unlock FPS:";
    case 49001: return "PC Settings";   // PC: the PC Settings row's label, not a game message (flp_load2.cpp)
    case 4150: return "Controls";       // PC: "Controller Display", now the Controls page (presets, bindings)
    // the Controller Display's labels the controller presets change (platform/pc_camera.h); "Roll/Evade" (the right
    // stick) is asked for every frame the screen is up, which tells pc_camera so
    case 4203:
        platform::pc_camera::note_controller_screen(2);
        return highlighted(platform::pc_camera::diagram_label(platform::pc_camera::kLabelRightStick, true));
    case 4209: return highlighted(platform::pc_camera::diagram_label(platform::pc_camera::kLabelLeftStick, true));   // "Walk / Run"
    case 4201: return highlighted(platform::pc_camera::diagram_label(platform::pc_camera::kLabelL1, true));          // "Block"
    case 4005: return highlighted(platform::pc_camera::diagram_label(platform::pc_camera::kLabelSelect, true));      // "Pause"
    case 4202: return highlighted(platform::pc_camera::diagram_label(platform::pc_camera::kLabelStart, true));       // "Menus"
    // (Custom: the button labels show the action now on each button)
    case 4204: return highlighted(platform::pc_camera::diagram_label(platform::pc_camera::kLabelTriangle, true));    // "Heavy Attack"
    case 4208: return highlighted(platform::pc_camera::diagram_label(platform::pc_camera::kLabelCircle, true));      // "Grab"
    case 4205: return highlighted(platform::pc_camera::diagram_label(platform::pc_camera::kLabelCross, true));       // "Jump"
    case 4206: return highlighted(platform::pc_camera::diagram_label(platform::pc_camera::kLabelSquare, true));      // "Light Attack"
    case 4207: return highlighted(platform::pc_camera::diagram_label(platform::pc_camera::kLabelR1, true));          // "Action/Interact"
    case 4200: return highlighted(platform::pc_camera::diagram_label(platform::pc_camera::kLabelL2, true));          // "Use Magic"
    default: return nullptr;
    }
}

}  // namespace gowc::game
