// SuperMedo God of War Collection PC - the player's own copy of the game.
//
// The port carries no game files: everything is read from the player's PS3 copy of God of War Collection
// (made from the US disc, BCUS98229), either a folder dump (the folder holding PS3_GAME) or a decrypted .iso.
// cellFs (sdk/cellfs.cpp) serves /dev_bdvd and /app_home from it, and never writes into it.
//
// Where it is, in this order: GOWC_DISC (--game on the command line sets it); "disc=" in gowc.ini next to the exe (a path relative to the exe's
// folder works too); a development build's fixed copy (GOWC_DEV_COPY); a copy next to the exe (a folder holding PS3_GAME, or an .iso,
// in the exe's folder or one below). When none is usable a dialog asks for the folder or the .iso and keeps the
// answer in gowc.ini (and in GOWC_DISC, so the games the launcher starts get it even when gowc.ini can't be
// written).
#pragma once
#include <filesystem>

namespace gowc::game_copy {

struct Location {
    std::filesystem::path root;   // the folder holding PS3_GAME, or the .iso; empty: none
    bool iso = false;
    bool flat = false;            // root holds PS3_GAME's contents itself (USRDIR, PARAM.SFO)
};

// (PC feature) "--game <path>" or "--game=<path>" on the command line: the copy for this run (it goes in GOWC_DISC,
// so the games gamesel starts get it too). Nothing is kept in gowc.ini.
void read_args(int argc, char** argv);

// The copy in use, found without asking (root empty when none is set up).
const Location& location();

// First thing in the exes' main(): finds the copy; when none is usable, asks for one. false: the player quit.
bool ensure();

// The launcher's "change game copy": asks for another copy, the dialogs over `owner` (an HWND, may be null).
// true when one was chosen and saved: the caller restarts so that everything reads from it.
bool choose(void* owner);

}  // namespace gowc::game_copy
