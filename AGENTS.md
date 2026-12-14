# AGENTS.md

God of War Collection PC is a hand-written C++ source port of the PS3 **God of War** and **God of War II** to Windows,
on a Direct3D 12 renderer. There is no emulator: the PS3 code is decompiled by hand. The games read the player's own
PS3 disc dump, read only.

## Rules

- **Never write to the player's install, saves or disc dump.** That means the installed copy and its data
  (`~/.local/share/gowc-pc` on Linux) and the PS3 game copy. Do your work in the repository and `build/`.
- **Match the PS3 in decompiled code.** Write it by hand, keep the PS3 address tag comments on decompiled
  functions and globals, and keep big-endian game data and 32-bit game pointers in the repo's own types. See
  [docs/DECOMP_GUIDE.md](docs/DECOMP_GUIDE.md).
- **PC-only additions are marked and opt-in.** Comment them as PC additions (`PC feature`, `PC harness`, or
  `no PS3 counterpart`). They default to off, or to the PS3 behaviour, and change nothing when off.
- **Commit and push only when the user asks.**

## Use the agent harness

The agent harness lets you build the games, run them, control them and look inside them. It's documented in
[docs/AGENT_HARNESS.md](docs/AGENT_HARNESS.md); the code is in `tools/harness/` (host side) and the `harness`
folders under `src/` (game side). Use it for any task that touches the games. A change isn't done when it compiles;
it's done when you've seen it work in the game.

- **Find out what it can do** from the tools themselves: `tools/harness/gowc-harness --help`, the running game's own
  command list, and the `gowc-harness` MCP server in `.mcp.json`. These stay current; lists copied into notes don't.
- **Reproduce first, then verify.** Show the problem in the running game, make the change, then show it fixed. Use
  screenshots, game state, logs or recordings, and look at what you capture.
- **Go straight to what you need** (a level, a save point, a cutscene, a menu, an input) instead of playing up to it.
- **Make checks repeatable.** Write what you verified as a scenario in `tools/harness/scenarios/`, so others can run
  it again.
- **Be a good guest on the user's machine.** Run off-screen by default, and show a window only when a person asks
  to watch. Run as few game instances as the task needs, each on its own port. Always stop what you launch.

## Extend the harness when it falls short

The harness is meant to grow with the work. If it can't do something your task needs, such as a piece of game state,
a way to reach a scene, an input, a check, or a capture, add that capability instead of working around it or
guessing. Then use it.

- Add it on the side that fits: game commands and run-time switches in the game's `harness` code, general machinery
  in the harness core, and host-side tools in `tools/harness/` (Python standard library only).
- Make every new capability usable both from the command line and through the MCP server.
- Hooks in game code must do nothing unless the harness is enabled.
- Add tests, and update [docs/AGENT_HARNESS.md](docs/AGENT_HARNESS.md) in the same change, so the next agent can find
  it.

## Further reading

- [README.md](README.md): what the port is, how to play it and how to build it
- [docs/AGENT_HARNESS.md](docs/AGENT_HARNESS.md): the harness guide and command reference
- [docs/AGENT_HARNESS_PROTOCOL.md](docs/AGENT_HARNESS_PROTOCOL.md): the harness wire protocol
- [docs/HARNESS_ENV.md](docs/HARNESS_ENV.md): the `GOWC_*` debug environment variables
- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md): memory model, code layout, SPU and GPU design
- [docs/DECOMP_GUIDE.md](docs/DECOMP_GUIDE.md): decompilation rules, address tags, GOW1 and GOW2 code sharing
