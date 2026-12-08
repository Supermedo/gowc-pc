// SuperMedo God of War Collection PC - decompiled GOW1: the visited-levels table reset when Pandora's temple
// is entered (A's behaviours.cpp visited_level_enter calls it when Pand00B is entered
// right after Pand00A). Table 0x5615d0: a count, then 0x78 entries of {name[12], save stream id}.
#include <cstring>

#include "gow1/game/script_entities.h"
#include "sdk/libc.h"

extern "C" gowc::u8 g_005615d0[0x784];

namespace gowc::game {

void tu_000b6060_clear_pair();   // 0xb6164 game_start.cpp

namespace {
struct VisitedEntry {
    char name[0x0c];   // +0x00
    be<s32> id;        // +0x0c
};
static_assert(sizeof(VisitedEntry) == 0x10);
}  // namespace

// Only the last two levels stay: their names move to entries 0 and 1 (with no saved state, id -1), all the
// others are emptied and the count becomes 2. The first record's level is entry 0 when it is the first of
// those names (case-blind), else entry 1, and the second record takes the other one. Then the save stream's
// pair is cleared.
// @gow1 000dbf74
void visited_levels_keep_last_two() {
    auto* count = reinterpret_cast<be<u32>*>(g_005615d0);
    auto* e = reinterpret_cast<VisitedEntry*>(g_005615d0 + 4);
    const s32 n = s32(u32(*count));
    std::memcpy(e[0].name, e[n - 2].name, sizeof(e[0].name));
    e[0].id = -1;
    std::memcpy(e[1].name, e[n - 1].name, sizeof(e[1].name));
    e[1].id = -1;
    const char* first = ptr<char>(u32(*reinterpret_cast<const be<u32>*>(
                            reinterpret_cast<u8*>(g_visited_records[0].level.get()) + 0x34))) + 0x38;
    g_visited_records[0].entry = u16(sdk::stricmp(first, e[0].name) != 0 ? 1 : 0);
    g_visited_records[1].entry = u16(1 - u32(u16(g_visited_records[0].entry)));
    for (s32 i = 2; i < n; ++i) {
        e[i].id = -1;
        e[i].name[0] = 0;
    }
    *count = 2;
    tu_000b6060_clear_pair();
}

}  // namespace gowc::game

