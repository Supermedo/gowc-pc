// SuperMedo God of War Collection PC - Linux PC feature (no PS3 counterpart):
// Self-contained dynamic loader for libSDL3.so.0 (windowing, Vulkan surface, keyboard/gamepad input, audio).
// Avoids requiring SDL3 development headers on immutable Linux distros (e.g. Bazzite/SteamOS).
#pragma once
#ifndef _WIN32

#include <atomic>
#include <cstdint>
#include <cstring>
#include <dlfcn.h>
#include <mutex>
#include <type_traits>

namespace gowc::platform::sdl3 {

using SDL_InitFlags = uint32_t;
using SDL_WindowFlags = uint64_t;
using SDL_JoystickID = uint32_t;
using SDL_AudioDeviceID = uint32_t;
using SDL_AudioFormat = uint32_t;

struct SDL_Window;
struct SDL_Gamepad;
struct SDL_AudioStream;

constexpr SDL_InitFlags kInitAudio = 0x00000010u;
constexpr SDL_InitFlags kInitVideo = 0x00000020u;
constexpr SDL_InitFlags kInitGamepad = 0x00002000u;

constexpr SDL_WindowFlags kWindowFullscreen = 0x0000000000000001ull;
constexpr SDL_WindowFlags kWindowHidden = 0x0000000000000008ull;
constexpr SDL_WindowFlags kWindowResizable = 0x0000000000000020ull;
constexpr SDL_WindowFlags kWindowMinimized = 0x0000000000000040ull;
constexpr SDL_WindowFlags kWindowInputFocus = 0x0000000000000200ull;
constexpr SDL_WindowFlags kWindowHighPixelDensity = 0x0000000000002000ull;
constexpr SDL_WindowFlags kWindowVulkan = 0x0000000010000000ull;

constexpr SDL_AudioDeviceID kAudioDefaultPlayback = 0xFFFFFFFFu;
constexpr SDL_AudioFormat kAudioF32LE = 0x8120u;

constexpr uint32_t kEventQuit = 0x100u;
constexpr uint32_t kEventWindowShown = 0x202u;
constexpr uint32_t kEventWindowResized = 0x206u;
constexpr uint32_t kEventWindowPixelSizeChanged = 0x207u;
constexpr uint32_t kEventWindowMinimized = 0x209u;
constexpr uint32_t kEventWindowRestored = 0x20Bu;
constexpr uint32_t kEventWindowFocusGained = 0x20Eu;
constexpr uint32_t kEventWindowFocusLost = 0x20Fu;
constexpr uint32_t kEventWindowCloseRequested = 0x210u;
constexpr uint32_t kEventKeyDown = 0x300u;
constexpr uint32_t kEventMouseMotion = 0x400u;
constexpr uint32_t kEventMouseWheel = 0x403u;
constexpr uint32_t kEventGamepadAdded = 0x653u;
constexpr uint32_t kEventGamepadRemoved = 0x654u;

struct SDL_AudioSpec {
    SDL_AudioFormat format;
    int channels;
    int freq;
};

union SDL_Event {
    uint32_t type;
    uint8_t padding[128];
};

// SDL_GamepadButton enum (verified against libSDL3.so.0 3.4.22)
enum GamepadButton : int {
    kBtnSouth = 0,          // A / Cross
    kBtnEast = 1,           // B / Circle
    kBtnWest = 2,           // X / Square
    kBtnNorth = 3,          // Y / Triangle
    kBtnBack = 4,
    kBtnGuide = 5,
    kBtnStart = 6,
    kBtnLeftStick = 7,
    kBtnRightStick = 8,
    kBtnLeftShoulder = 9,
    kBtnRightShoulder = 10,
    kBtnDpadUp = 11,
    kBtnDpadDown = 12,
    kBtnDpadLeft = 13,
    kBtnDpadRight = 14,
};

// SDL_GamepadAxis enum
enum GamepadAxis : int {
    kAxisLeftX = 0,
    kAxisLeftY = 1,
    kAxisRightX = 2,
    kAxisRightY = 3,
    kAxisLeftTrigger = 4,
    kAxisRightTrigger = 5,
};

using SDL_AudioStreamCallback = void (*)(void*, SDL_AudioStream*, int, int);

struct Api {
    void* lib = nullptr;
    bool ok = false;

    bool (*Init)(SDL_InitFlags) = nullptr;
    bool (*InitSubSystem)(SDL_InitFlags) = nullptr;
    void (*Quit)() = nullptr;
    const char* (*GetError)() = nullptr;
    void (*free_fn)(void*) = nullptr;

    SDL_Window* (*CreateWindow)(const char*, int, int, SDL_WindowFlags) = nullptr;
    void (*DestroyWindow)(SDL_Window*) = nullptr;
    bool (*GetWindowSizeInPixels)(SDL_Window*, int*, int*) = nullptr;
    bool (*SetWindowTitle)(SDL_Window*, const char*) = nullptr;
    bool (*SetWindowSize)(SDL_Window*, int, int) = nullptr;
    bool (*SetWindowFullscreen)(SDL_Window*, bool) = nullptr;
    SDL_WindowFlags (*GetWindowFlags)(SDL_Window*) = nullptr;

    bool (*PollEvent)(SDL_Event*) = nullptr;
    void (*PumpEvents)() = nullptr;
    const bool* (*GetKeyboardState)(int*) = nullptr;
    // (requests #8 #76, issue #106; optional: the game runs without them)
    uint32_t (*GetMouseState)(float*, float*) = nullptr;
    bool (*HideCursor)() = nullptr;
    bool (*ShowCursor)() = nullptr;

    SDL_JoystickID* (*GetGamepads)(int*) = nullptr;
    SDL_Gamepad* (*OpenGamepad)(SDL_JoystickID) = nullptr;
    void (*CloseGamepad)(SDL_Gamepad*) = nullptr;
    bool (*GetGamepadButton)(SDL_Gamepad*, int) = nullptr;
    int16_t (*GetGamepadAxis)(SDL_Gamepad*, int) = nullptr;
    bool (*RumbleGamepad)(SDL_Gamepad*, uint16_t, uint16_t, uint32_t) = nullptr;
    void (*UpdateGamepads)() = nullptr;

    bool (*Vulkan_LoadLibrary)(const char*) = nullptr;
    const char* const* (*Vulkan_GetInstanceExtensions)(uint32_t*) = nullptr;
    bool (*Vulkan_CreateSurface)(SDL_Window*, void*, const void*, uint64_t*) = nullptr;
    void (*Vulkan_DestroySurface)(void*, uint64_t, const void*) = nullptr;
    void* (*Vulkan_GetVkGetInstanceProcAddr)() = nullptr;

    SDL_AudioStream* (*OpenAudioDeviceStream)(SDL_AudioDeviceID, const SDL_AudioSpec*, SDL_AudioStreamCallback, void*) = nullptr;
    bool (*PutAudioStreamData)(SDL_AudioStream*, const void*, int) = nullptr;
    int (*GetAudioStreamQueued)(SDL_AudioStream*) = nullptr;
    bool (*ResumeAudioStreamDevice)(SDL_AudioStream*) = nullptr;
    void (*DestroyAudioStream)(SDL_AudioStream*) = nullptr;

    Api() {
        lib = ::dlopen("libSDL3.so.0", RTLD_LAZY | RTLD_LOCAL);
        if (!lib) lib = ::dlopen("libSDL3.so", RTLD_LAZY | RTLD_LOCAL);
        if (!lib) return;
        auto load = [&](auto& fn, const char* name) -> bool {
            fn = reinterpret_cast<std::remove_reference_t<decltype(fn)>>(::dlsym(lib, name));
            return fn != nullptr;
        };
        ok = load(Init, "SDL_Init") &&
             load(InitSubSystem, "SDL_InitSubSystem") &&
             load(Quit, "SDL_Quit") &&
             load(GetError, "SDL_GetError") &&
             load(free_fn, "SDL_free") &&
             load(CreateWindow, "SDL_CreateWindow") &&
             load(DestroyWindow, "SDL_DestroyWindow") &&
             load(GetWindowSizeInPixels, "SDL_GetWindowSizeInPixels") &&
             load(SetWindowTitle, "SDL_SetWindowTitle") &&
             load(SetWindowSize, "SDL_SetWindowSize") &&
             load(SetWindowFullscreen, "SDL_SetWindowFullscreen") &&
             load(GetWindowFlags, "SDL_GetWindowFlags") &&
             load(PollEvent, "SDL_PollEvent") &&
             load(PumpEvents, "SDL_PumpEvents") &&
             load(GetKeyboardState, "SDL_GetKeyboardState") &&
             load(GetGamepads, "SDL_GetGamepads") &&
             load(OpenGamepad, "SDL_OpenGamepad") &&
             load(CloseGamepad, "SDL_CloseGamepad") &&
             load(GetGamepadButton, "SDL_GetGamepadButton") &&
             load(GetGamepadAxis, "SDL_GetGamepadAxis") &&
             load(RumbleGamepad, "SDL_RumbleGamepad") &&
             load(UpdateGamepads, "SDL_UpdateGamepads") &&
             load(Vulkan_LoadLibrary, "SDL_Vulkan_LoadLibrary") &&
             load(Vulkan_GetInstanceExtensions, "SDL_Vulkan_GetInstanceExtensions") &&
             load(Vulkan_CreateSurface, "SDL_Vulkan_CreateSurface") &&
             load(Vulkan_DestroySurface, "SDL_Vulkan_DestroySurface") &&
             load(Vulkan_GetVkGetInstanceProcAddr, "SDL_Vulkan_GetVkGetInstanceProcAddr") &&
             load(OpenAudioDeviceStream, "SDL_OpenAudioDeviceStream") &&
             load(PutAudioStreamData, "SDL_PutAudioStreamData") &&
             load(GetAudioStreamQueued, "SDL_GetAudioStreamQueued") &&
             load(ResumeAudioStreamDevice, "SDL_ResumeAudioStreamDevice") &&
             load(DestroyAudioStream, "SDL_DestroyAudioStream");
        load(GetMouseState, "SDL_GetMouseState");
        load(HideCursor, "SDL_HideCursor");
        load(ShowCursor, "SDL_ShowCursor");
    }
};

inline const Api& api() {
    static const Api instance;
    return instance;
}

inline bool init_subsystem_locked(SDL_InitFlags flags) {
    static std::mutex mx;
    std::lock_guard<std::mutex> lk(mx);
    const Api& s = api();
    return s.ok && s.InitSubSystem(flags);
}

// Shared keyboard snapshot updated on the window/event thread, read lock-free from input_bindings.cpp.
// Indexed by Win32 VK code (0..255). Atomic bytes prevent cross-thread data races.
inline std::atomic<uint8_t> (&key_state())[256] {
    static std::atomic<uint8_t> state[256] = {};
    return state;
}

inline bool key_down(int vk) {
    return vk > 0 && vk < 256 && key_state()[vk].load(std::memory_order_relaxed) != 0;
}

// Convert SDL3 USB-HID scancode table into Win32 VK_* key_state[] snapshot.
inline void update_key_state_from_sdl(const bool* sc, int num) {
    if (!sc || num <= 0) return;
    bool next[256] = {};
    auto has = [&](int code) { return code >= 0 && code < num && sc[code]; };
    for (int i = 0; i < 26; ++i) next['A' + i] = has(4 + i);
    for (int i = 0; i < 9; ++i) next['1' + i] = has(30 + i);
    next['0'] = has(39);
    next[0x0D] = has(40) || has(88);   // VK_RETURN (Return or KP_Enter)
    next[0x1B] = has(41);              // VK_ESCAPE
    next[0x08] = has(42);              // VK_BACK
    next[0x09] = has(43);              // VK_TAB
    next[0x20] = has(44);              // VK_SPACE
    next[0xBD] = has(45);              // VK_OEM_MINUS
    next[0xBB] = has(46);              // VK_OEM_PLUS
    next[0xDB] = has(47);              // VK_OEM_4 '['
    next[0xDD] = has(48);              // VK_OEM_6 ']'
    next[0xDC] = has(49);              // VK_OEM_5 '\'
    next[0xBA] = has(51);              // VK_OEM_1 ';'
    next[0xDE] = has(52);              // VK_OEM_7 '\''
    next[0xC0] = has(53);              // VK_OEM_3 '`'
    next[0xBC] = has(54);              // VK_OEM_COMMA
    next[0xBE] = has(55);              // VK_OEM_PERIOD
    next[0xBF] = has(56);              // VK_OEM_2 '/'
    next[0x14] = has(57);              // VK_CAPITAL
    for (int i = 0; i < 12; ++i) next[0x70 + i] = has(58 + i);   // VK_F1..VK_F12
    next[0x2D] = has(73);              // VK_INSERT
    next[0x24] = has(74);              // VK_HOME
    next[0x21] = has(75);              // VK_PRIOR (PgUp)
    next[0x2E] = has(76);              // VK_DELETE
    next[0x23] = has(77);              // VK_END
    next[0x22] = has(78);              // VK_NEXT (PgDn)
    next[0x27] = has(79);              // VK_RIGHT
    next[0x25] = has(80);              // VK_LEFT
    next[0x28] = has(81);              // VK_DOWN
    next[0x26] = has(82);              // VK_UP
    next[0x6F] = has(84);              // VK_DIVIDE
    next[0x6A] = has(85);              // VK_MULTIPLY
    next[0x6D] = has(86);              // VK_SUBTRACT
    next[0x6B] = has(87);              // VK_ADD
    for (int i = 0; i < 9; ++i) next[0x61 + i] = has(89 + i);   // VK_NUMPAD1..9
    next[0x60] = has(98);              // VK_NUMPAD0
    next[0x6E] = has(99);              // VK_DECIMAL
    next[0xA2] = has(224);             // VK_LCONTROL
    next[0xA0] = has(225);             // VK_LSHIFT
    next[0xA4] = has(226);             // VK_LMENU
    next[0xA3] = has(228);             // VK_RCONTROL
    next[0xA1] = has(229);             // VK_RSHIFT
    next[0xA5] = has(230);             // VK_RMENU
    next[0x11] = next[0xA2] || next[0xA3];   // VK_CONTROL
    next[0x10] = next[0xA0] || next[0xA1];   // VK_SHIFT
    next[0x12] = next[0xA4] || next[0xA5];   // VK_MENU
    auto& dst = key_state();
    for (int i = 0; i < 256; ++i) dst[i].store(next[i] ? 1u : 0u, std::memory_order_relaxed);
}

}  // namespace gowc::platform::sdl3
#endif
