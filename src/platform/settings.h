// SuperMedo God of War Collection PC - the PC settings (settings.ini beside the exe).
//
// Both games show some of these in their own Options menu (rows the PS3 hid or that mean nothing on PC, relabelled;
// see the games' FLP_ShellA patches). Values are read and written from any thread. set() applies the value at once and rewrites the file.
#pragma once

namespace gowc::platform::settings {

enum Key {
    kFullscreen,      // 0 windowed, 1 borderless fullscreen: Alt+Enter / F11 (kept here)
    kTextureFilter,   // 0 the game's own, 1 anisotropic 8x, 2 anisotropic 16x (file only)
    kVibration,       // 0 off, 1 on (the controller's motors; GOW2: file only)
    kBackgroundAudio, // 1 the sound plays on while the window is in the background, 0 muted there (file only)
    kWindowWidth,     // the window's client size at start (file only)
    kWindowHeight,
    kUnlockedFps,     // 0 the game's 60 FPS, 1 unlocked (the game steps by each frame's real time, so it keeps its speed)
    kMaxFps,          // the limit while unlocked; 0: the monitor's refresh rate (twice it with VSync off) (file only)
    kRenderScale,     // the render resolution against the game's 720p: 1 720p, 2 1440p, 3 2160p (the window is
                      // resized to it too, as far as the screen allows)
    kVSync,           // 1 frames shown on the monitor's refresh, 0 at once (tearing allowed, no waiting)
    kAntiAliasing,    // 0 the game's own, 1 also FXAA over the finished picture (not with an upscaler on)
    // upscaling, see platform/rsx/upscale.h. In the file by name: Upscaler=Off|DLSS|FSR,
    // UpscaleMode=Native|Quality|Balanced|Performance|UltraPerformance (Native: DLAA / FSR Native AA), Sharpness=0..10.
    // With an upscaler on, RenderScale is not used: the picture is made at the window's size and the 3D scene at the
    // mode's share of it. Changes apply at once.
    kUpscaler,        // 0 off, 1 NVIDIA DLSS, 2 AMD FSR
    kUpscaleMode,     // 0 native, 1 quality, 2 balanced, 3 performance, 4 ultra performance
    kSharpness,       // 0..10
    kShowFps,         // (issue #59) 1: the frame rate at the picture's top left (F3 turns it on / off)
    kRenderHeight,    // (issue #51) 0: RenderScale; else the render resolution in lines (1080: 1080p, 1.5 x 720p), in
                      // place of RenderScale (file only: the Options row keeps its three values)
    // PC feature: the camera (platform/pc_camera.h). All at the game's own by default.
    kCameraFov,       // the gameplay camera's field of view in percent (its half angle's tangent scaled): 100 the game's
    kCameraDistance,  // the gameplay camera's distance from the point it looks at, percent: 100 the game's (80..130)
    kPhotoMode,       // 1: an R3 tap (or F2) in play stops the world for a free camera with the HUD hidden, 0 off
    kControlPreset,   // the controller preset (platform/pc_camera.h): 0 Classic (the original PS2 controls), 1 Classic+, 2 Modern,
                      // 3 Southpaw, 4 Custom. In the file by name: ControlPreset=Classic|ClassicPlus|Modern|Southpaw|Custom
    kCustomButtons,   // the Custom preset's buttons: 3 bits an action (pc_camera.h kRemap order), the button it is on
    kCustomFlags,     // the Custom preset's extras: bits 0-1 the right stick (0 roll, 1 camera, 2 Southpaw), 2 Rage on R3,
                      // 3 Circle goes back, 4 Start pauses, 7 set up (copied from the preset it was entered from)
    // (PC feature) how hard the motors run while Vibration is on (sdk/pad.cpp cellPadSetActDirect): 0 Light, 1 Original
    // (the games' own levels), 2 Strong, 3 Max (default). In the file by name: VibrationStrength=Light|Original|Strong|Max
    kVibrationStrength,
    // (PC test feature) the DLSS model (NGX render preset for every mode): 0 Auto (the DLSS DLL's own pick), 1 preset K
    // (DLSS 4 transformer), 2 preset M (DLSS 4.5), 3 preset L (DLSS 4.5). In the file by name: DLSSModel=Auto|K|M|L
    kDlssModel,
    // (PC features, requests #79 #106 #111 #97)
    kFpsCounterSize,  // the frame rate counter's size: 0 Small, 1 Medium, 2 Large (the first one's). In the file by
                      // name: FPSCounterSize=Small|Medium|Large
    kHideCursor,      // 1: the mouse pointer is hidden over the game's picture until the mouse moves (back after
                      // 2 seconds still), 0 always shown
    kHudOpacity,      // the HUD's opacity in play, percent (100 the game's own; menus are not changed)
    kTrophySound,     // 1: a short chime with a trophy's pop-up (the port's own sound), 0 silent
    kAutoQte,         // (request #11) 1: the games' quick-time prompts answered for the player (platform/pc_assist.h)
    // (request #13) cheats, all off by default (platform/pc_assist.h): the meters kept full, the red orbs multiplied
    kCheatHealth,     // 1: health kept full
    kCheatMagic,      // 1: magic kept full
    kCheatRage,       // 1: the rage meter kept full (once the game has given the rage)
    kOrbMultiplier,   // red orbs picked up count 0: x1, 1: x2, 2: x5, 3: x10
    kWideScreen,      // (requests #31, #48, #116) 1: a window wider than 16:9 filled with a wider view (platform/pc_wide.h)
    kTextureDump,     // (request #19, file only) 1: each texture written to textures/dump/<game>/ (platform/rsx/tex_pack.h)
    kCostume,         // (request #87) a new game's costume: 0 the game's choice, 1.. the game's costumes (pc_assist.h)
    kGameAA,          // PC feature: 1 the games' own antialiasing (the 3D scene drawn twice as wide), 0 without it: half the
                      // pixels, and see-through effects shaded every 2x2 pixels where the GPU can (D3D12 only; not with an
                      // upscaler on)
    kKeyCount
};

int get(Key k);
inline bool fps_unlocked() { return get(kUnlockedFps) != 0; }
// (issue #51) the render resolution against 720p (RenderHeight / 720, or RenderScale), and a number that changes
// with it (render targets made under another one are made again)
inline float render_scale() { const int h = get(kRenderHeight); return h ? float(h) / 720.0f : float(get(kRenderScale)); }
inline unsigned render_scale_gen() { const int h = get(kRenderHeight); return h ? 0x10000u + unsigned(h) : unsigned(get(kRenderScale)); }
void set(Key k, int v);
// rewrite settings.ini now (PC controls: platform/input_bindings.cpp keeps its "Bind.*" lines in the same file)
void save_now();

// (an Options row shows RenderScale as 0 / 1 / 2: menu_value / from_menu)
inline int menu_value(Key k, int v) { return k == kRenderScale ? v - 1 : v; }
inline int from_menu(Key k, int v) { return k == kRenderScale ? v + 1 : v; }

// the setting an Options row's variable stands for (the name after the movie source's "PS2_" prefix, e.g.
// "PC_VSync"); -1 for any other name. GOW1's names have the length of the PS2 names they replace in place.
int menu_var(const char* name);

// the name a key's value is written with in settings.ini (null: written as a number)
const char* value_name(Key k, int v);
// the key's own name in settings.ini ("VSync"); null for an out-of-range key
const char* key_name(Key k);
// (PC Settings' reset) the key's value when settings.ini does not set it
int default_value(Key k);

}  // namespace gowc::platform::settings
