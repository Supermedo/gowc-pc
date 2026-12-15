#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>

namespace gowc {

// Exact 24 PS3 actions from src/platform/input_bindings.h (settings.ini: Bind.<id>=key1,key2,pad).
enum class ControlAction : int {
    Cross = 0, Circle, Square, Triangle, L1, R1, L2, R2, L3, R3, Start, Select,
    Up, Down, Left, Right,
    LsUp, LsDown, LsLeft, LsRight,
    RsUp, RsDown, RsLeft, RsRight,
    Count
};

// Exact XInput/gamepad input enum from src/platform/input_bindings.h.
enum class PadInput : uint8_t {
    None = 0, A, B, X, Y, LB, RB, LT, RT, LS, RS, Menu, View,
    Up, Down, Left, Right,
    LsUp, LsDown, LsLeft, LsRight,
    RsUp, RsDown, RsLeft, RsRight,
    Count
};

constexpr int kControlActionCount = static_cast<int>(ControlAction::Count);
constexpr int kPadInputCount = static_cast<int>(PadInput::Count);

struct ControlBinding {
    uint16_t key[2] = {0, 0};  // Windows VK codes (0 = unbound)
    PadInput pad = PadInput::None;
};

struct ControlsConfig {
    std::array<ControlBinding, kControlActionCount> bindings{};
    uint16_t menu_key = 0x70;  // VK_F1

    ControlsConfig();
};

ControlBinding default_control_binding(ControlAction action);
const char* control_action_id(ControlAction action);
const char* control_action_name(ControlAction action);
const char* pad_input_id(PadInput p);
const char* pad_input_name(PadInput p);
PadInput pad_input_from_id(std::string_view id);

// Windows virtual-key code <-> settings.ini token conversion (matches src/platform/input_bindings.cpp).
std::string vk_display_name(uint16_t vk);
std::string vk_ini_token(uint16_t vk);
uint16_t vk_from_token(std::string_view token);

// Load/save Bind.* and ControlsKey in <game_dir>/settings.ini losslessly (preserves graphics settings & comments).
ControlsConfig load_controls_config(const std::filesystem::path& game_dir);
std::string format_binding_value(const ControlBinding& b);
bool save_control_binding_patch(const std::filesystem::path& game_dir, ControlAction action, const ControlBinding& b);
bool save_controls_menu_key_patch(const std::filesystem::path& game_dir, uint16_t vk);
bool reset_controls_to_defaults(const std::filesystem::path& game_dir, ControlsConfig& out_cfg);

}  // namespace gowc
