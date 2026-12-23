// SuperMedo God of War Collection PC - PC feature (no PS3 counterpart): where the port keeps the player's files.
//
// Everything the exes write (saves, trophies, settings.ini, gowc.ini, gowc.log, the shader caches, texture dumps) and
// the mods and textures folders are next to the exe. RecompLauncher (recomplauncher.json) keeps a game's files in a
// folder of its own, which it names in RECOMPLAUNCHER_DATA: with it set they are in that folder instead.
#pragma once
#include <filesystem>

namespace gowc::data_dir {

// RECOMPLAUNCHER_DATA (made when it isn't there yet), empty when it isn't set
const std::filesystem::path& launcher_data();

// launcher_data(), or the exe's folder
const std::filesystem::path& path();

// started by RecompLauncher (RECOMPLAUNCHER is set): it installs the updates, and the exes write nowhere else
bool under_launcher();

}  // namespace gowc::data_dir
