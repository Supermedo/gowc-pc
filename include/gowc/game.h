// SuperMedo God of War Collection PC - per-game values in code both games share.
//
// The game targets compile shared code once per game with GOWC_GAME=1 (gow1) or 2 (gow2). A value that is the
// same code's operand but differs between the games (a PS3 address used as a value, a table size, a
// constant) is written GOWC_PICK(gow1 value, gow2 value). PS3 globals need no pick: code names them, and
// each game's executable has its own (see docs/DECOMP_GUIDE.md, "Code both games share").
// Not for src/sdk or src/platform: that library is built once for both games.
#pragma once

#if !defined(GOWC_GAME) || (GOWC_GAME != 1 && GOWC_GAME != 2)
#error "gowc/game.h: GOWC_GAME must be 1 or 2 (game targets only, not the platform library)"
#endif

#define GOWC_PICK(gow1, gow2) (GOWC_GAME == 1 ? (gow1) : (gow2))
