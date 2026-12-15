// SuperMedo God of War Collection PC - PC feature (no PS3 counterpart): the launcher's fourth item, CREDITS on the
// disc's menu pictures, becomes SETTINGS (it opens the PC Settings screen, platform/pc_menu.h). The word is put
// together from the disc's own letters, at start, in the player's copies of the four pictures (no disc art is
// shipped): see settings_item.cpp.
#pragma once
#include <cstdint>

namespace gowc::gamesel {

// pics: the four menu pictures (0 GOD OF WAR lit, 1 GOD OF WAR II lit, 2 the bonus line lit, 3 CREDITS lit), each
// 1280x720 ARGB (4 bytes a texel: A R G B), `pitch` bytes a row. false (the pictures untouched): the lines were not
// where the US disc (BCUS98229) has them
bool credits_to_settings(uint8_t* pics[4], uint32_t pitch);

}  // namespace gowc::gamesel
