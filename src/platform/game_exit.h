// SuperMedo God of War Collection PC - PC feature (no PS3 counterpart; issue #74): Exit to launcher and Exit to
// desktop, the last rows of the games' PC Settings screen (F1, Select + Start, Options > PC Settings), after Close.
// Each asks first ("Exit to desktop? Press again", "Unsaved progress lost"): what was not saved is lost, as when
// the window is closed.
// A save being written is finished first. Exit to launcher starts gamesel.exe from the game's folder, with the
// game's working directory and environment (as the launcher started the game), then the game closes as its
// window's close button does. Exit to launcher is there only on Windows and when gamesel.exe is next to the game.
#pragma once

namespace gowc::platform::game_exit {

// the rows (both games' main(), before the game starts)
void install();

// (sdk/savedata.cpp) a save being written: an exit waits until it is done
struct SaveWrite {
    SaveWrite();
    ~SaveWrite();
    SaveWrite(const SaveWrite&) = delete;
    SaveWrite& operator=(const SaveWrite&) = delete;
};

}  // namespace gowc::platform::game_exit
