#include "controls.hpp"
#include "game_settings.hpp"
#include "util.hpp"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <utility>
#include <vector>

namespace fs = std::filesystem;

namespace gowc {
namespace {
using namespace gowc::util;

// Standard Windows VK codes (defined explicitly so this module builds cleanly on Linux without <windows.h>).
constexpr uint16_t kVkLButton = 0x01;
constexpr uint16_t kVkRButton = 0x02;
constexpr uint16_t kVkMButton = 0x04;
constexpr uint16_t kVkXButton1 = 0x05;
constexpr uint16_t kVkXButton2 = 0x06;
constexpr uint16_t kVkBack = 0x08;
constexpr uint16_t kVkTab = 0x09;
constexpr uint16_t kVkReturn = 0x0D;
constexpr uint16_t kVkShift = 0x10;
constexpr uint16_t kVkControl = 0x11;
constexpr uint16_t kVkMenu = 0x12;
constexpr uint16_t kVkCapital = 0x14;
constexpr uint16_t kVkEscape = 0x1B;
constexpr uint16_t kVkSpace = 0x20;
constexpr uint16_t kVkPrior = 0x21;
constexpr uint16_t kVkNext = 0x22;
constexpr uint16_t kVkEnd = 0x23;
constexpr uint16_t kVkHome = 0x24;
constexpr uint16_t kVkLeft = 0x25;
constexpr uint16_t kVkUp = 0x26;
constexpr uint16_t kVkRight = 0x27;
constexpr uint16_t kVkDown = 0x28;
constexpr uint16_t kVkInsert = 0x2D;
constexpr uint16_t kVkDelete = 0x2E;
constexpr uint16_t kVkNumpad0 = 0x60;
constexpr uint16_t kVkNumpad1 = 0x61;
constexpr uint16_t kVkNumpad2 = 0x62;
constexpr uint16_t kVkNumpad3 = 0x63;
constexpr uint16_t kVkNumpad4 = 0x64;
constexpr uint16_t kVkNumpad5 = 0x65;
constexpr uint16_t kVkNumpad6 = 0x66;
constexpr uint16_t kVkNumpad7 = 0x67;
constexpr uint16_t kVkNumpad8 = 0x68;
constexpr uint16_t kVkNumpad9 = 0x69;
constexpr uint16_t kVkMultiply = 0x6A;
constexpr uint16_t kVkAdd = 0x6B;
constexpr uint16_t kVkSubtract = 0x6D;
constexpr uint16_t kVkDecimal = 0x6E;
constexpr uint16_t kVkDivide = 0x6F;
constexpr uint16_t kVkF1 = 0x70;
constexpr uint16_t kVkF24 = 0x87;
constexpr uint16_t kVkLShift = 0xA0;
constexpr uint16_t kVkRShift = 0xA1;
constexpr uint16_t kVkLControl = 0xA2;
constexpr uint16_t kVkRControl = 0xA3;
constexpr uint16_t kVkLMenu = 0xA4;
constexpr uint16_t kVkRMenu = 0xA5;
constexpr uint16_t kVkOem1 = 0xBA;
constexpr uint16_t kVkOemPlus = 0xBB;
constexpr uint16_t kVkOemComma = 0xBC;
constexpr uint16_t kVkOemMinus = 0xBD;
constexpr uint16_t kVkOemPeriod = 0xBE;
constexpr uint16_t kVkOem2 = 0xBF;
constexpr uint16_t kVkOem3 = 0xC0;
constexpr uint16_t kVkOem4 = 0xDB;
constexpr uint16_t kVkOem5 = 0xDC;
constexpr uint16_t kVkOem6 = 0xDD;
constexpr uint16_t kVkOem7 = 0xDE;

struct ActionDef {
    const char* id;
    const char* name;
    ControlBinding def;
};

constexpr ActionDef kActions[kControlActionCount] = {
    {"Cross",    "Cross",           {{kVkSpace, 'K'},  PadInput::A}},
    {"Circle",   "Circle",          {{'L', 0},         PadInput::B}},
    {"Square",   "Square",          {{'J', 0},         PadInput::X}},
    {"Triangle", "Triangle",        {{'I', 0},         PadInput::Y}},
    {"L1",       "L1",              {{'Q', 0},         PadInput::LB}},
    {"R1",       "R1",              {{'E', 0},         PadInput::RB}},
    {"L2",       "L2",              {{'1', 0},         PadInput::LT}},
    {"R2",       "R2",              {{'3', 0},         PadInput::RT}},
    {"L3",       "L3",              {{0, 0},           PadInput::LS}},
    {"R3",       "R3",              {{0, 0},           PadInput::RS}},
    {"Start",    "Start",           {{kVkReturn, 0},   PadInput::Menu}},
    {"Select",   "Select",          {{kVkBack, 0},     PadInput::View}},
    {"Up",       "D-pad Up",        {{kVkUp, 0},       PadInput::Up}},
    {"Down",     "D-pad Down",      {{kVkDown, 0},     PadInput::Down}},
    {"Left",     "D-pad Left",      {{kVkLeft, 0},     PadInput::Left}},
    {"Right",    "D-pad Right",     {{kVkRight, 0},    PadInput::Right}},
    {"LsUp",     "Left Stick Up",   {{'W', 0},         PadInput::LsUp}},
    {"LsDown",   "Left Stick Down", {{'S', 0},         PadInput::LsDown}},
    {"LsLeft",   "Left Stick Left", {{'A', 0},         PadInput::LsLeft}},
    {"LsRight",  "Left Stick Right",{{'D', 0},         PadInput::LsRight}},
    {"RsUp",     "Right Stick Up",  {{0, 0},           PadInput::RsUp}},
    {"RsDown",   "Right Stick Down",{{0, 0},           PadInput::RsDown}},
    {"RsLeft",   "Right Stick Left",{{0, 0},           PadInput::RsLeft}},
    {"RsRight",  "Right Stick Right",{{0, 0},          PadInput::RsRight}},
};

constexpr const char* kPadNames[kPadInputCount] = {
    "-", "A", "B", "X", "Y", "LB", "RB", "LT", "RT", "LS", "RS", "Menu", "View",
    "D-pad Up", "D-pad Down", "D-pad Left", "D-pad Right",
    "LS Up", "LS Down", "LS Left", "LS Right",
    "RS Up", "RS Down", "RS Left", "RS Right",
};

constexpr const char* kPadIds[kPadInputCount] = {
    "None", "A", "B", "X", "Y", "LB", "RB", "LT", "RT", "LS", "RS", "Menu", "View",
    "DUp", "DDown", "DLeft", "DRight",
    "LsUp", "LsDown", "LsLeft", "LsRight",
    "RsUp", "RsDown", "RsLeft", "RsRight",
};

struct VkName {
    uint16_t vk;
    const char* name;
};

constexpr VkName kVkNames[] = {
    {kVkSpace, "Space"}, {kVkReturn, "Enter"}, {kVkBack, "Bksp"}, {kVkTab, "Tab"}, {kVkEscape, "Esc"},
    {kVkUp, "Up"}, {kVkDown, "Down"}, {kVkLeft, "Left"}, {kVkRight, "Right"}, {kVkShift, "Shift"},
    {kVkLShift, "LShift"}, {kVkRShift, "RShift"}, {kVkControl, "Ctrl"}, {kVkLControl, "LCtrl"},
    {kVkRControl, "RCtrl"}, {kVkMenu, "Alt"}, {kVkLMenu, "LAlt"}, {kVkRMenu, "RAlt"}, {kVkCapital, "Caps"},
    {kVkInsert, "Ins"}, {kVkDelete, "Del"}, {kVkHome, "Home"}, {kVkEnd, "End"}, {kVkPrior, "PgUp"},
    {kVkNext, "PgDn"}, {kVkOem1, ";"}, {kVkOem2, "/"}, {kVkOem3, "`"}, {kVkOem4, "["}, {kVkOem5, "\\"},
    {kVkOem6, "]"}, {kVkOem7, "'"}, {kVkOemComma, ","}, {kVkOemPeriod, "."}, {kVkOemMinus, "-"},
    {kVkOemPlus, "="}, {kVkLButton, "Mouse1"}, {kVkRButton, "Mouse2"}, {kVkMButton, "Mouse3"},
    {kVkXButton1, "Mouse4"}, {kVkXButton2, "Mouse5"}, {kVkNumpad0, "Num0"}, {kVkNumpad1, "Num1"},
    {kVkNumpad2, "Num2"}, {kVkNumpad3, "Num3"}, {kVkNumpad4, "Num4"}, {kVkNumpad5, "Num5"},
    {kVkNumpad6, "Num6"}, {kVkNumpad7, "Num7"}, {kVkNumpad8, "Num8"}, {kVkNumpad9, "Num9"},
    {kVkAdd, "Num+"}, {kVkSubtract, "Num-"}, {kVkMultiply, "Num*"}, {kVkDivide, "Num/"}, {kVkDecimal, "Num."},
};

}  // namespace

ControlsConfig::ControlsConfig() {
    for (int i = 0; i < kControlActionCount; ++i) {
        bindings[static_cast<size_t>(i)] = kActions[i].def;
    }
    menu_key = kVkF1;
}

ControlBinding default_control_binding(ControlAction action) {
    int idx = static_cast<int>(action);
    if (idx < 0 || idx >= kControlActionCount) return {};
    return kActions[idx].def;
}

const char* control_action_id(ControlAction action) {
    int idx = static_cast<int>(action);
    return (idx >= 0 && idx < kControlActionCount) ? kActions[idx].id : "";
}

const char* control_action_name(ControlAction action) {
    int idx = static_cast<int>(action);
    return (idx >= 0 && idx < kControlActionCount) ? kActions[idx].name : "";
}

const char* pad_input_id(PadInput p) {
    int idx = static_cast<int>(p);
    return (idx >= 0 && idx < kPadInputCount) ? kPadIds[idx] : "None";
}

const char* pad_input_name(PadInput p) {
    int idx = static_cast<int>(p);
    return (idx >= 0 && idx < kPadInputCount) ? kPadNames[idx] : "-";
}

PadInput pad_input_from_id(std::string_view id) {
    std::string_view t = trim_sv(id);
    for (int i = 0; i < kPadInputCount; ++i) {
        if (iequals_ascii(t, kPadIds[i])) return static_cast<PadInput>(i);
    }
    return PadInput::None;
}

std::string vk_display_name(uint16_t vk) {
    if (vk == 0) return "-";
    for (const auto& k : kVkNames) {
        if (k.vk == vk) return k.name;
    }
    if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9')) {
        return std::string(1, static_cast<char>(vk));
    }
    if (vk >= kVkF1 && vk <= kVkF24) {
        return "F" + std::to_string(vk - kVkF1 + 1);
    }
    return "#" + std::to_string(vk);
}

std::string vk_ini_token(uint16_t vk) {
    if (vk == 0) return "-";
    std::string n = vk_display_name(vk);
    if (n.empty() || n.find_first_of(",=;#") != std::string::npos) {
        return "#" + std::to_string(vk);
    }
    return n;
}

uint16_t vk_from_token(std::string_view token) {
    std::string_view t = trim_sv(token);
    if (t.empty() || t == "-") return 0;
    if (t.front() == '#') {
        std::string num(t.substr(1));
        char* end = nullptr;
        long v = std::strtol(num.c_str(), &end, 10);
        if (end != num.c_str() && v > 0 && v < 256) return static_cast<uint16_t>(v);
        return 0;
    }
    if (t.size() == 1) {
        char c = t[0];
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
        if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) return static_cast<uint16_t>(c);
    }
    if (t.size() >= 2 && (t[0] == 'F' || t[0] == 'f')) {
        std::string num(t.substr(1));
        if (is_all_digits(num)) {
            int fnum = std::atoi(num.c_str());
            if (fnum >= 1 && fnum <= 24) return static_cast<uint16_t>(kVkF1 + fnum - 1);
        }
    }
    for (const auto& k : kVkNames) {
        if (iequals_ascii(t, k.name)) return k.vk;
    }
    return 0;
}

std::string format_binding_value(const ControlBinding& b) {
    return vk_ini_token(b.key[0]) + "," + vk_ini_token(b.key[1]) + "," + pad_input_id(b.pad);
}

ControlsConfig load_controls_config(const fs::path& game_dir) {
    ControlsConfig cfg;
    fs::path ini_path = game_dir / "settings.ini";
    std::ifstream in(ini_path, std::ios::binary);
    if (!in) return cfg;

    std::string line;
    bool first = true;
    while (std::getline(in, line)) {
        if (first) {
            first = false;
            if (line.size() >= 3 && static_cast<uint8_t>(line[0]) == 0xEF &&
                static_cast<uint8_t>(line[1]) == 0xBB && static_cast<uint8_t>(line[2]) == 0xBF) {
                line.erase(0, 3);
            }
        }
        std::string_view sv = trim_sv(line);
        if (sv.empty() || sv.front() == ';' || sv.front() == '#') continue;
        auto eq = sv.find('=');
        if (eq == std::string_view::npos) continue;
        std::string_view k = trim_sv(sv.substr(0, eq));
        std::string_view v = trim_sv(sv.substr(eq + 1));

        if (iequals_ascii(k, "ControlsKey")) {
            uint16_t vk = vk_from_token(v);
            cfg.menu_key = vk ? vk : kVkF1;
            continue;
        }
        if (istarts_with_ascii(k, "Bind.")) {
            std::string_view action_sv = k.substr(5);
            for (int i = 0; i < kControlActionCount; ++i) {
                if (!iequals_ascii(action_sv, kActions[i].id)) continue;
                size_t c1 = v.find(',');
                size_t c2 = (c1 == std::string_view::npos) ? std::string_view::npos : v.find(',', c1 + 1);
                std::string_view f0 = (c1 == std::string_view::npos) ? v : v.substr(0, c1);
                std::string_view f1 = (c1 == std::string_view::npos)
                                          ? std::string_view{}
                                          : (c2 == std::string_view::npos ? v.substr(c1 + 1) : v.substr(c1 + 1, c2 - c1 - 1));
                std::string_view f2 = (c2 == std::string_view::npos) ? std::string_view{} : v.substr(c2 + 1);
                ControlBinding b{};
                b.key[0] = vk_from_token(f0);
                b.key[1] = vk_from_token(f1);
                b.pad = pad_input_from_id(f2);
                cfg.bindings[static_cast<size_t>(i)] = b;
                break;
            }
        }
    }
    return cfg;
}

bool save_control_binding_patch(const fs::path& game_dir, ControlAction action, const ControlBinding& b) {
    int idx = static_cast<int>(action);
    if (idx < 0 || idx >= kControlActionCount) return false;
    std::vector<std::pair<std::string, std::string>> updates = {
        {std::string("Bind.") + kActions[idx].id, format_binding_value(b)},
    };
    return save_game_setting_patch(game_dir, updates);
}

bool save_controls_menu_key_patch(const fs::path& game_dir, uint16_t vk) {
    uint16_t eff = vk ? vk : kVkF1;
    std::vector<std::pair<std::string, std::string>> updates = {
        {"ControlsKey", vk_ini_token(eff)},
    };
    return save_game_setting_patch(game_dir, updates);
}

bool reset_controls_to_defaults(const fs::path& game_dir, ControlsConfig& out_cfg) {
    out_cfg = ControlsConfig{};
    std::vector<std::pair<std::string, std::string>> updates;
    updates.reserve(kControlActionCount + 1);
    updates.emplace_back("ControlsKey", vk_ini_token(out_cfg.menu_key));
    for (int i = 0; i < kControlActionCount; ++i) {
        updates.emplace_back(std::string("Bind.") + kActions[i].id,
                             format_binding_value(out_cfg.bindings[static_cast<size_t>(i)]));
    }
    return save_game_setting_patch(game_dir, updates);
}

}  // namespace gowc
