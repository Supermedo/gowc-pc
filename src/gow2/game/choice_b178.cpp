// SuperMedo God of War Collection PC - decompiled GOW2: the choice menu opened (GOW1
// game_choice_open 0x33cfc in src/gow1/game/game_object_b.cpp, GOW2's game object fields and message style).
// Checked against the asm.
#include <cstdio>

#include "gowc/types.h"

extern "C" {
extern char g_005761d0[0x24];   // the "Menu %d" name of a choice without text
}

namespace gowc::game {
s32 game_msg_lookup2(s32 id, be<u32>* first, be<u32>* kind);   // 0x30274 (game_object2.cpp)
void game_prompts_redraw2(u32 g);                             // 0x31bc0 (game_object2.cpp)
void game_hud_off2(u8* g, u32 all);                           // 0x3c3b8 (player_hud2.cpp)
void game_prompt_controls2(u8* g, s32 on);                    // 0x3013c (game_object2.cpp)
void game_flash_stop2(u8*);                                   // 0x301c0 (twins_b173.cpp)

namespace {
be<u32>& gw(u8* g, u32 off) { return *reinterpret_cast<be<u32>*>(g + off); }
u32 msg(u32 first, u32 i) { return *ptr<be<u32>>(first + i * 4); }
}  // namespace

// @gow2 0003c5ec  the choice menu `choice` opened with message style `kind` (0x19..0x64: +0xc8, +0x1fc4 0; any
// other: +0x1fc4 = kind, style 0x4b). A prompt (+0x1f9c, with its pick-up info +0x1ff8 / +0x1ff0), a choice
// (+0x1fa0) or a held prompt (+0x1fa4) still up is taken down first. The heading lines (up to 3, before the "--"
// line) go to +0xcc..+0xd4, the options (up to 5) to +0xd8..+0xe8; +0x300 is the option count plus ten per heading
// line, +0x390 the '*' option (its '*' skipped) or the last one. A choice with no text is a "Menu <id>" Yes / No
// menu. Then +0x1fb0 -1, +0x1fa0 the choice, +0x394 0 and the controls taken.
void game_choice_open2(u8* g, s32 choice, s32 kind) {
    if (u32(gw(g, 0x1f9c)) != 0) {
        gw(g, 0x2fc) = 0u;
        game_prompts_redraw2(addr_of(g));
        game_flash_stop2(g);
        const u32 info = gw(g, 0x1ff8);
        gw(g, 0x21c) = 1u;
        gw(g, 0x1f9c) = 0u;
        gw(g, 0x1fbc) = 0u;
        if (info != 0) {
            gw(g, 0x314) = 0u;
            gw(g, 0x1ff8) = 0u;
            game_prompts_redraw2(addr_of(g));
            if (u32(gw(g, 0x1ff0)) != 0) {
                gw(g, 0x308) = 0u;
                gw(g, 0x1ff0) = 0u;
                game_prompts_redraw2(addr_of(g));
                gw(g, 0x1ff8) = 0u;
                gw(g, 0x1ff4) = 0u;
            }
        }
        gw(g, 0x1fb4) = 0u;
    }
    if (u32(gw(g, 0x1fa0)) != 0) {
        gw(g, 0x300) = 0u;
        gw(g, 0x390) = 1u;
        game_prompts_redraw2(addr_of(g));
        gw(g, 0x1fa0) = 0u;
        gw(g, 0x21c) = 1u;
    }
    if (u32(gw(g, 0x1fa4)) != 0) {
        gw(g, 0x6c) = 0u;
        gw(g, 0x1fa4) = 0u;
        gw(g, 0x324) = 0u;
        game_prompts_redraw2(addr_of(g));
    }
    if (u32(kind - 0x19) <= 0x4bu) {
        gw(g, 0xc8) = u32(kind);
        gw(g, 0x1fc4) = 0u;
    } else {
        gw(g, 0x1fc4) = u32(kind);
        gw(g, 0xc8) = 0x4bu;
    }
    be<u32> first_be = 0;
    const s32 n = game_msg_lookup2(choice, &first_be, nullptr);
    if (n == 0) {
        std::sprintf(g_005761d0, "Menu %d", choice);
        gw(g, 0xd8) = addr_of("Yes");
        gw(g, 0xdc) = addr_of("No");
        gw(g, 0x300) = 0xcu;
        gw(g, 0xcc) = addr_of(g_005761d0);
        gw(g, 0x390) = 1u;
        game_prompts_redraw2(addr_of(g));
        game_hud_off2(g, 1);
        gw(g, 0x21c) = 1u;
    } else {
        const u32 first = first_be;
        s32 heading = 0;   // the "--" line (the heading lines before it)
        s32 star = 0;      // the '*' option (1-based), 0: none
        for (s32 i = 0; i < n; ++i) {
            const char* line = ptr<const char>(msg(first, u32(i)));
            if (line[0] == '-' && line[1] == '-') {
                heading = i;
                continue;
            }
            if (heading != 0 && line[0] == '*') star = i - heading;
        }
        const s32 options = n - heading - 1;
        if (heading > 0) gw(g, 0xcc) = msg(first, 0);
        if (heading > 1) gw(g, 0xd0) = msg(first, 1);
        if (heading > 2) gw(g, 0xd4) = msg(first, 2);
        for (s32 k = 0; k < 5; ++k)
            if (options > k) gw(g, 0xd8 + 4 * u32(k)) = msg(first, u32(heading + 1 + k));
        s32 chosen = options;
        if (star != 0) {
            chosen = star;
            if (star >= 1 && star <= 5) {
                be<u32>& option = gw(g, 0xd8 + 4 * u32(star - 1));
                option = u32(option) + 1;   // past the '*'
            }
        }
        gw(g, 0x300) = u32(options + heading * 10);
        gw(g, 0x390) = u32(chosen);
        game_prompts_redraw2(addr_of(g));
        if (heading != 0) game_hud_off2(g, 1);
        else gw(g, 0x1fa0) = 0u;
        gw(g, 0x21c) = 1u;
    }
    *reinterpret_cast<be<f32>*>(g + 0x1fb0) = -1.0f;
    gw(g, 0x1fa0) = u32(choice);
    gw(g, 0x394) = 0u;
    game_prompt_controls2(g, 1);
}

}  // namespace gowc::game
