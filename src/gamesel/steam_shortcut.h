// SuperMedo God of War Collection PC - PC feature (no PS3 counterpart): "Add to Steam", a row of the launcher's PC
// Settings screen. It puts this launcher in the Steam library of the account last signed in on this PC as a
// non-Steam game ("God of War Collection PC"), with a cover, banner, background and logo made at that moment from
// the player's own game copy (PS3_GAME/PIC1.PNG and ICON0.PNG: no disc art is shipped).
//
// Steam keeps its list of non-Steam games (userdata/<account>/config/shortcuts.vdf) in memory and writes it back,
// so a running Steam is closed first (steam.exe -shutdown, after a second press) and started again after. The list
// is kept as it was beside it (shortcuts.vdf.gowc-backup). Pictures the player already has for the entry are kept.
// GOWC_STEAM_DIR (test aid): another Steam folder (a copy), used in place of the installed one.
#pragma once
#include <cstdint>
#include <vector>

namespace gowc::gamesel::steam {

// reads a file of the game copy by its PS3 path (/dev_bdvd/...): the launcher's cellFs reader
using ReadFile = bool (*)(const char* ps3_path, std::vector<uint8_t>& out);

// at start, after the game copy is set up: finds Steam and its account. false: no Steam here (no row)
bool init(ReadFile read);

// the row: the text after "Add to Steam" (any thread) and Enter on it (the pad's thread)
const char* value();
void press();

}  // namespace gowc::gamesel::steam
