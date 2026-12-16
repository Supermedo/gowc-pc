// SuperMedo God of War Collection PC - PC feature: the games' own PS3 trophies on the PC.
//
// The games unlock their trophies through sceNpTrophy (gow1/platform/trophy.cpp, the same code in both games). On
// the PC the trophy set comes from the player's own copy of the game: PS3_GAME/TROPDIR/<comm id>/TROPHY.TRP, the
// disc's trophy pack (names, descriptions, grades and icons, read through cellFs, never written). Nothing of it is
// in the port. An unlock is kept in userdata/trophies/<comm id>.txt (one line per trophy: its id and the time),
// shows a pop-up over the game (the overlay, pc_overlay.cpp), and the platinum unlocks itself once every trophy
// under it is unlocked, as the PS3 does. PC Settings has the list (pc_menu.cpp).
//
// TROPHY.TRP: a big-endian header (0xdca24d00, version, file size, entry count, entry size 0x40), then the entries
// (a 32-byte name, offset u64, size u64, flags), then the files: TROPCONF.SFM (each trophy's grade, hidden flag and
// platinum), TROP.SFM (the names and descriptions, UTF-8 XML), ICON0.PNG and TROP000.PNG... (240x240 RGBA).
#pragma once
#include <cstdint>

#include "platform/pc_ui.h"

namespace gowc::platform::trophies {

// (sceNpTrophyCreateContext, the games' trophy thread) the set the game uses: its communication id ("NPWR00950")
// and number; loads it from the game copy and the saved unlocks (once: a second call does nothing)
void open_set(const char* comm_id, int num);
// (sceNpTrophyUnlockTrophy) unlocks trophy `id` once: saved, and its pop-up queued. Returns the platinum's id when
// this unlock completed the set (the platinum is unlocked and shown too), else -1
int unlock(int id);

// the set (any thread)
bool loaded();
const char* set_title();   // e.g. "God of War® Trophies" (Latin-1, as pc_ui text draws it)
int count();
int unlocked_count();
struct Info {
    int id = 0;
    char grade = 'B';            // 'P' platinum, 'G' gold, 'S' silver, 'B' bronze
    bool hidden = false;
    bool unlocked = false;
    int64_t time = 0;            // the unlock's time (unix seconds; 0 not known)
    const char* name = "";       // Latin-1 (the texts and icons stay while the program runs)
    const char* detail = "";
    const uint32_t* icon = nullptr;   // premultiplied BGRA, icon_w x icon_h (null: none)
    int icon_w = 0, icon_h = 0;
};
// the set's index-th trophy (in id order)
bool info(int index, Info& out);
// the grade's name ("Bronze", ...) and colour (0..1)
const char* grade_name(char grade);
ui::Rgba grade_colour(char grade);
// a small gem in the grade's colour, centred on (cx, cy), `r` its half size
void grade_gem(ui::Canvas& c, float cx, float cy, float r, char grade, float alpha = 1.0f);

// (the overlay, RSX thread) once a frame before drawing: moves the pop-ups on; true while one shows
bool popup_tick();
// (the overlay) the pop-up of this frame, at the game image's top right
void draw_popup(ui::Canvas& c);

}  // namespace gowc::platform::trophies
