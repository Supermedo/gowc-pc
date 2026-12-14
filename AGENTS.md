# AGENTS.md

God of War Collection PC is a native Windows x64 source port of PS3 **God of War** and **God of War II** (BCUS98229), decompiled by hand into C++20 on a Direct3D 12 renderer. There is no emulator or JIT. Both games read the player's own PS3 disc dump in place, read-only.

## Repository layout

- `include/gowc/` — core types (`be<T>`, `bep<T>`), arena allocator, size/offset asserts
- `src/engine/` — engine code shared by both games (compiled once per game with `GOWC_GAME=1|2`)
- `src/gow1/`, `src/gow2/` — per-game code (`src/gow2/shared_files.txt` lists GOW1 files compiled into `gow2` too)
- `src/sdk/` — PC implementations of PS3 SDK libraries (libc, FIOS, pad, audio, SPU jobs, GCM)
- `src/platform/` — Windows layer: D3D12 renderer, window, input bindings, settings, PC menus, agent harness core (`src/platform/harness/`)
- `src/gamesel/` — PC game-select launcher
- `tools/harness/` — host-side agent harness (Python 3.9+ stdlib only): CLI, MCP server, runner, symbols, scenarios, tests
- `docs/` — architecture, decompilation guide, harness guide/protocol, env var catalog

## Building

On Linux (cross-compiles Windows x64 exes in podman with `llvm-mingw`, ~15–20 s on 16 cores once the container image exists):

```sh
tools/harness/build/build.sh gow1 gow2 gamesel
# Or via the harness CLI (default target: gow1):
tools/harness/gowc-harness build gow1
```

On Windows (MSYS2 **CLANG64** shell; harness runner paths on Windows are untested):

```sh
cmake -S . -B build -G Ninja -DCMAKE_CXX_COMPILER=clang++
cmake --build build --target gow1 gow2 gamesel
```

Built harness exes go to `build/harness/cmake/`.

## Using the agent harness

An MCP server named **`gowc-harness`** is configured in `.mcp.json` (`tools/harness/gowc-harness-mcp`, 37 `gowc_*` tools). You can also drive the harness from the shell with `tools/harness/gowc-harness` (all output is JSON):

```sh
tools/harness/gowc-harness build gow1
tools/harness/gowc-harness launch gow1 --fixed-step     # off-screen 1280x720 via headless gamescope
tools/harness/gowc-harness status --pretty              # tick, frame, paused, fps, window
tools/harness/gowc-harness state --pretty               # level, flow state, ready, hero pos/stats, camera
tools/harness/gowc-harness goto dest01 --shot /tmp/d.png  # load a level from menu or play, wait until ready, shoot
tools/harness/gowc-harness raw movie_play name=a01mp01  # GOW1 cutscene; skip with: pad "f0+4:cross"
tools/harness/gowc-harness shot -o /tmp/frame.png       # capture 1280x720 PNG
tools/harness/gowc-harness pause                        # park game thread at next tick
tools/harness/gowc-harness step 10                      # advance exactly 10 ticks
tools/harness/gowc-harness press cross --ticks 6 --wait # send PS3 pad input
tools/harness/gowc-harness var god 1                    # flip a runtime debug variable
tools/harness/gowc-harness raw creatures limit=4        # call any game-specific command
tools/harness/gowc-harness logs                         # read gowc.log ring (stderr is in build/harness/logs/)
tools/harness/gowc-harness stop                         # stop cleanly when done
```

Key things to remember when driving the game:

- **Ticks vs frames**: a tick is one pad port-0 read (one per frame in play, thousands per frame during movies and level loads). Wait on `--frames` during movies/loads.
- **Movies**: they poll the pad thousands of times a frame and end on a *released* face button: use frame-timed pad steps (`pad "f0+4:cross"`), not `press --ticks`.
- **Pause + shot**: taking a screenshot while paused unparks a few ticks until a frame flips, then re-parks.
- **Harness unit tests** (no game or container needed): `python3 -m unittest discover -s tools/harness/tests`.

## Rules

- **Never touch the player's installation or disc dump.** Do not write to `~/.local/share/gowc-pc` (installed copy, saves, prefix) or the PS3 disc dump. The harness runner isolates all build outputs, saves, logs, and its own Wine prefix under `build/harness/`.
- **Prefer off-screen mode** (the default) when you need screenshots, or `--headless` when you do not. Only pass `--visible` when a human asks to watch the window.
- **Stop what you launch.** Always run `gowc-harness stop` (or `gowc_stop`) when finished so no background Proton/gamescope process is left behind.
- **Match PS3 behaviour in decompiled code.** Hand-written C++ only; no machine-translated code. Keep PS3 address tags (`// @gow1 0016670c @gow2 001a2b10`) on every decompiled function and global. Use `be<T>` and `bep<T>` for big-endian PS3 data and 32-bit game pointers (everything lives below 4 GB).
- **Mark PC-only additions clearly** in comments (`PC feature`, `PC harness`, `no PS3 counterpart`) and never let them change behaviour when disabled.

## Further reading

- [docs/AGENT_HARNESS.md](docs/AGENT_HARNESS.md) — full harness guide, cookbook, and command/variable tables
- [docs/AGENT_HARNESS_PROTOCOL.md](docs/AGENT_HARNESS_PROTOCOL.md) — TCP JSON-lines wire protocol and Python module contract
- [docs/HARNESS_ENV.md](docs/HARNESS_ENV.md) — catalog of all 173 `GOWC_*` debug environment variables
- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) — memory model, code layout, SPU/GPU design
- [docs/DECOMP_GUIDE.md](docs/DECOMP_GUIDE.md) — decompilation rules, address tags, GOW1/GOW2 sharing
