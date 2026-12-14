# AGENTS.md

God of War Collection PC is a hand-written C++ source port of the PS3 **God of War** and **God of War II** to Windows,
on a Direct3D 12 renderer. There is no emulator: the PS3 code is decompiled by hand. The games read the player's own
PS3 disc dump, read only.

## Platforms

The games are Windows programs, and development works from Windows or Linux:
- **Windows:** you build natively with MSYS2's CLANG64 toolchain and run the games directly.
- **Linux:** the build cross-compiles the Windows exes, and the games run under Proton.

The agent harness hides the difference: the same commands build, launch, control and stop the games on both. Run
`tools/harness/gowc-harness doctor` to see what this machine still needs.

## Rules

- **Never write to the player's own copy of the port, their saves or their disc dump.** The player's copy is the
  folder they installed or unzipped the port into, with its `userdata` saves, settings and `gowc.ini`; the disc dump
  is wherever `gowc.ini` points. The harness builds, runs and saves only under `build/harness/` in the repository.
  Work there and in the source tree.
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
- **Be a good guest on the user's machine.** Use the harness's default mode, where test games don't show on screen
  or take focus, and show a window only when a person asks to watch. Run as few game instances as the task needs,
  each on its own port. Always stop what you launch.

## Skills

Step-by-step playbooks for common jobs (verifying a change, extending the harness, debugging a crash, checking what
the game draws, writing scenarios, and more) are in `.agents/skills/<name>/SKILL.md`.
- **Use the matching skill** before you start one of those jobs, instead of improvising.
- **Write a new skill** when you work out a workflow others will repeat, or update the existing one when a workflow
  changes.

Claude Code reads the same files through the `.claude/skills` link. Git checks that link out as a real link only
where symbolic links are enabled; on Windows that means Developer Mode plus `git config core.symlinks true`.
Otherwise point your tool at `.agents/skills` directly.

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
