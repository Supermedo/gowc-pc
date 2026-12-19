# Agent harness

The agent harness lets a coding agent or a developer build, launch, drive, inspect, and verify God of War Collection PC (`gow1.exe`, `gow2.exe`, `gamesel.exe`, plus native Linux `gow1`/`gow2` ELF builds via `--native`) without manual interaction. You can pause and step the game tick by tick, send PS3 controller inputs, capture screenshots, read and write game memory and settings, flip debug variables at run time, and query game-specific state such as hero position, enemies, levels, and script variables.

Every feature is exposed over two interfaces: a command-line tool (`tools/harness/gowc-harness`) that prints JSON, and an MCP stdio server (`tools/harness/gowc-harness-mcp`, configured in `.mcp.json`) with 40 `gowc_*` tools. Both speak the same JSON-lines TCP protocol on `127.0.0.1:28771`. The wire protocol and Python module contract are in [AGENT_HARNESS_PROTOCOL.md](AGENT_HARNESS_PROTOCOL.md); the `GOWC_*` environment variables are cataloged in [HARNESS_ENV.md](HARNESS_ENV.md).

```text
agent / shell ── MCP (stdio) ──► tools/harness/gowc-harness-mcp (32 gowc_* tools) ─┐
agent / shell ── CLI ──────────► tools/harness/gowc-harness (37 subcommands) ──────┤ HarnessClient
                                                                                   ▼
                                                 TCP 127.0.0.1:28771 (one JSON object per line)
                                                                                   ▼
              gow1.exe / gow2.exe / gamesel.exe (Windows off-screen, or Wine / Proton under gamescope):
                src/platform/harness/  (TCP server, pause/step/wait/shot/pad/log, 25 core commands)
                src/gow1/harness/      (19 GOW1 commands, 8 GOW1 runtime vars)
                src/gow2/harness/      (16 GOW2 commands; 10 GOW2 runtime vars in src/gow2/game/)
```

---

## Getting started: run the doctor

Run one check before building or launching to see what is ready and what is missing, with a concrete one-line fix for every problem:

```sh
# Linux / MSYS2 shell
tools/harness/gowc-harness doctor

# Windows Command Prompt / PowerShell
tools\harness\gowc-harness.cmd doctor

# Machine-readable JSON for scripts/agents, or prove the full launch chain headless on a spare port:
tools/harness/gowc-harness doctor --json --pretty
tools/harness/gowc-harness doctor --live
```

`doctor` exits `0` when every required prerequisite is present (optional checks like `ffmpeg` or not-yet-built exes appear as `warning`). It checks Python 3.9+, the repo layout, your PS3 game copy (read-only), built exes under `build/harness/cmake/`, free disk space, the default port, `ffmpeg`, `.mcp.json`, plus platform-specific tools (Windows: MSYS2 CLANG64, `clang++`/`cmake`/`ninja`/`zlib`, D3D12 GPU; Linux: `podman` and the build image, `gamescope`/`xvfb-run`, `umu-run`/Proton, and the harness Wine prefix). Over MCP, call `gowc_doctor` (with optional `live: true`).

---

## Requirements and one-time setup

### Linux host (verified)

- **Python 3.9+** (standard library only; no `pip install` needed).
- **podman**: builds the Windows x86_64 exes inside the `gowc-harness-builder` container (`llvm-mingw` UCRT + static `zlib`).
- **umu-run** and a **Proton** build (GE-Proton or Steam Proton): launches the Windows exes in a harness-owned Wine prefix. `runner.py` looks for `umu-run` in `$GOWC_HARNESS_UMU`, `$PATH`, then `~/.local/share/gowc-pc/umu/umu-run`, and falls back to calling `<proton>/proton waitforexitandrun` directly if `umu-run` is absent. Proton builds are auto-detected from `$GOWC_HARNESS_PROTON` or Steam/umu `compatibilitytools.d` and `steamapps/common` (preferring GE-Proton, then CachyOS, other custom builds, Experimental, Hotfix, stock).
- **gamescope**: provides off-screen D3D12/Vulkan rendering via `gamescope --backend headless` so screenshots work with no desktop window. Without it, default launches fall back to a visible desktop window (with a warning), and `--headless` falls back to `xvfb-run` if present.
- **Your own decrypted PS3 copy** of God of War Collection (BCUS98229 — folder with `PS3_GAME` or decrypted `.iso`; see [GAME_COPY.md](GAME_COPY.md)). The runner discovers it in strict order:
  1. `$GOWC_HARNESS_DISC`
  2. `tools/harness/harness.local.json`: `{"disc": "/path/to/BCUS98229"}`
  3. `${XDG_DATA_HOME:-~/.local/share}/gowc-pc/game/gowc.ini` (`disc=...` from an installed launcher)

One-time setup on Linux:

1. Point the runner at your game copy if it is not already in `~/.local/share/gowc-pc/game/gowc.ini`:
   ```sh
   printf '{"disc": "/path/to/BCUS98229"}\n' > tools/harness/harness.local.json
   ```
2. Pre-build the cross-compiler container image (optional; the first `build.sh` or `gowc-harness build` also builds it automatically):
   ```sh
   tools/harness/build/build.sh --build-image
   ```
   If `localhost/gowc-cpp-builder` exists locally, `build.sh` reuses it as the base image; otherwise it builds from `ubuntu:24.04`.
3. MCP clients that read `.mcp.json` at the repo root pick up the `gowc-harness` server automatically (`tools/harness/gowc-harness-mcp`).

The first `launch` initializes `build/harness/prefix/` and takes roughly a minute longer than subsequent launches.

#### Native Linux ELF builds (`--native` / `GOWC_HARNESS_NATIVE=1`)

On Linux, you can also build and drive the native Linux Vulkan/SDL3 `gow1` and `gow2` binaries directly without Wine, Proton, or `podman`:

```sh
tools/harness/gowc-harness build --native gow1 gow2
tools/harness/gowc-harness launch gow1 --native --fixed-step
# Or set GOWC_HARNESS_NATIVE=1 once in your environment:
GOWC_HARNESS_NATIVE=1 tools/harness/gowc-harness launch gow2 --headless --fixed-step
```

- `build --native` invokes `tools/linux/build_linux.py` and writes `build/linux/gow1` and `build/linux/gow2` (`gamesel` is Windows-only and rejected with exit code 2).
- `launch --native` writes POSIX `disc=` paths in `gowc.ini` and executes the binary directly. `--headless` needs no virtual display at all; default off-screen rendering runs inside `gamescope --backend headless` when installed, or falls back to `GOWC_VK_OFFSCREEN=1` (off-screen Vulkan, still zero desktop windows).
- Symbol resolution (`sym`, `peek`, `poke`, `call`, `crash`) parses both PE/COFF (`.exe`) and ELF64 (`.symtab`/`.dynsym`) binaries automatically. Raw `key` and `xpad` input injection, snapshots, and `gowc_crash.json` crash reporting all work on native Linux builds too.
- Over MCP, pass `native: true` to `gowc_build` / `gowc_launch`, or set `"launch": {"native": true}` in a scenario file.

### Windows host

The same commands work on Windows: `build`, `launch`, `goto`, `shot`, `stop`, `run`, `suite` and the MCP server.
The runner builds with MSYS2 CLANG64 (the README's build setup) and runs the exe directly. There is no gamescope, so
a test run gets an **off-screen window** instead (below).

Requirements:

- **Windows 10 or 11, 64-bit**, with a Direct3D 12 GPU (as for playing).
- **Python 3.9+ for Windows** (standard library only): the [python.org](https://www.python.org/) installer, or
  MSYS2 CLANG64's `mingw-w64-clang-x86_64-python`. Not MSYS's own `/usr/bin/python`: it is a Cygwin-style Python
  without the Windows process API, and the runner says so.
- **MSYS2 CLANG64** with the packages from the README:
  `pacman -S mingw-w64-clang-x86_64-clang mingw-w64-clang-x86_64-cmake mingw-w64-clang-x86_64-ninja mingw-w64-clang-x86_64-zlib`.
  You don't need to run the harness from the CLANG64 shell. `build` looks for the toolchain in this order:
  1. `%GOWC_HARNESS_TOOLCHAIN%`: the folder holding `clang++.exe` (`C:\msys64\clang64\bin`), the `clang64`
     folder, or the MSYS2 root. When it is set, nothing else is searched.
  2. The `clang++` on `PATH`, when it builds for MinGW (`clang++ -dumpmachine` is `x86_64-w64-windows-gnu`). An LLVM
     `clang++` for MSVC is skipped.
  3. The usual MSYS2 installs: `C:\msys64` (the installer), `%SystemDrive%\msys64`, `C:\tools\msys64`
     (Chocolatey), `%USERPROFILE%\scoop\apps\msys2\current` (Scoop).

  `cmake` and `ninja` come from the same folder (else `PATH`). The configure step passes the full paths of
  `clang++`, `ninja` and `windres` and puts that `bin` folder first on `PATH`, so CMake finds zlib there too. If
  something is missing, `build` exits with code 2 and names the `pacman` packages to install. A setup check can
  call `runner.find_windows_toolchain()`, which returns what it found and what is missing.
- **Your PS3 game copy**, found in this order (all read only):
  1. `%GOWC_HARNESS_DISC%`
  2. `tools\harness\harness.local.json`: `{"disc": "D:\\PS3\\BCUS98229"}`
  3. `build\gowc.ini`: the `disc=` line your own README build keeps after you picked the copy in `build\gamesel.exe`
  4. `%LOCALAPPDATA%\gowc-pc\game\gowc.ini`, then `%APPDATA%\gowc-pc\game\gowc.ini`

  A relative `disc=` path is relative to the folder its `gowc.ini` is in, as the game reads it. Paths are used as they are.
  There is no `Z:` mapping on Windows.

Setup and use, from the repository root in `cmd` or PowerShell (`gowc-harness.cmd` runs `python`):

```bat
tools\harness\gowc-harness.cmd build gow1 gow2 gamesel
tools\harness\gowc-harness.cmd launch gow1 --fixed-step
tools\harness\gowc-harness.cmd goto athn04a --shot a.png
tools\harness\gowc-harness.cmd stop
tools\harness\gowc-harness.cmd run tools\harness\scenarios\gow1_tour.json
```

In Git Bash or an MSYS2 shell, use `python tools/harness/gowc-harness ...`. The `#!/usr/bin/env python3` line may
find the Microsoft Store stub instead of your Python.

The MCP server: `.mcp.json` names `tools/harness/gowc-harness-mcp`, which Windows can't run by itself. Register it
for your checkout with `python` (for Claude Code: `claude mcp add gowc-harness -- python tools/harness/gowc-harness-mcp`)
or point your client at `tools\harness\gowc-harness-mcp.cmd`.

The build tree is `build\harness\cmake\`, as on Linux. A tree configured by the Linux podman build (its
`CMakeCache.txt` says `/src`) can't be reused: `build` stops and asks you to delete `build\harness\cmake`.

#### The off-screen window (`GOWC_OFFSCREEN`)

A Windows `launch` without `--visible` or `--headless` sets `GOWC_OFFSCREEN=1` (`display` is `offscreen-window`).
The game then:

- **shows** its window, so Direct3D 12 presents as usual. Screenshots, recordings and `--size` work. A screenshot
  reads the back buffer before `Present`, so it never depends on what the desktop shows.
- places it **just right of every monitor** (beyond `SM_XVIRTUALSCREEN + SM_CXVIRTUALSCREEN`), so no part of it is
  on a screen. Every later move is pinned there, including fullscreen (which takes the monitor's size), `window`
  resizes, and Windows moving windows back after a monitor change. Any size up to 16384 is allowed: a
  `--size 3440x1440` run on a 1080p desktop gets a real 3440x1440 window.
- gives it **no taskbar button and no Alt+Tab entry** (`WS_EX_TOOLWINDOW`). It is **never activated**
  (`WS_EX_NOACTIVATE`, `SWP_NOACTIVATE` on every move, `MA_NOACTIVATE` on clicks), so it never takes the focus. The
  game reads the keyboard only while its window has the focus, so your typing never reaches it. Injected `key` and
  `xpad` input works as usual.
- shows **no message boxes**: the PS3 dialogs answer yes/OK and a fatal error ends the process, as with
  `GOWC_HEADLESS`. It also opens **no console**: the exe starts with `CREATE_NO_WINDOW` and its output goes to
  `build\harness\logs\<game>-<port>.log`.

`status` and `window` report `"offscreen": true` and `"focused": false`. `--visible` shows a normal window. You
can also pass `--env GOWC_OFFSCREEN=0`. `GOWC_OFFSCREEN` works only together with `GOWC_HARNESS`: without the
harness it changes nothing.

A real **XInput controller** is still read, as on Linux. If you use a pad while a test runs, launch with
`--env GOWC_SCRIPT_ONLY=1` or run `input-mode --script-only`, so only scripted and injected input drives the
game.

`stop` sends the harness `quit` first and waits up to 5 s. Only if the game is still running does it call
`TerminateProcess`, through one handle it has checked against the recorded creation time (`proc_starttime`), so it
never ends a process that reused the PID. Processes the game started itself are left alone. `running` uses the same
check.

#### What has been verified on Windows

The Windows host side has been checked under Wine (Proton 11) running the python.org 3.12 embeddable Python, in an
isolated prefix inside a headless gamescope:

- `launch` (off-screen, `--visible`, `--size 3440x1440`), `status`, `shot`, `goto athn04a --shot`, `window` resize
  and fullscreen, `stop` and `stop --force`, and `running`.
- the `smoke_gow1` and `gow1_tour` scenarios (89 steps, 15 shots), a `suite`, and the MCP server over stdio.
- The window stayed off the virtual screen throughout: visible, tool window, no-activate, never the foreground
  window. `GOWC_OFFSCREEN=1` without `GOWC_HARNESS` gave a normal window.
- `build gow1 gow2 gamesel` with the real MSYS2 CLANG64 packages (Clang 23.1.7, CMake, Ninja, zlib) unpacked to
  the prefix's `C:\msys64`: found by the default search, configured, built all three exes (about 4 minutes), and
  rebuilt incrementally. The exes it built passed the scenarios above.

Not checked on a real Windows machine yet: how DWM treats a presenting window that is on no monitor (DXGI reports
`DXGI_STATUS_OCCLUDED` or success; both are fine for screenshots), monitor hot-plug while a test runs, and the
`.cmd` wrappers.

---

## Quick start

Every `gowc-harness` subcommand prints one JSON object to stdout (pass `--pretty` to indent it; only `logs -f` streams plain text).

```sh
# 1. Build (all three exes take ~15-20 s on 16 cores once the container image exists)
tools/harness/build/build.sh gow1 gow2 gamesel
# Or via the CLI (default target is gow1):
tools/harness/gowc-harness build gow1

# 2. Launch off-screen at 60 fps with deterministic 1/60 s steps (~5 s after prefix exists)
tools/harness/gowc-harness launch gow1 --fixed-step
# {"pid":12345,"port":28771,"run_dir":".../build/harness/run/gow1","log":".../build/harness/logs/gow1-28771.log","game":"gow1","display":"headless-gamescope","ok":true}

# 3. Inspect
tools/harness/gowc-harness status --pretty
# {
#   "id": 1, "ok": true, "tick": 312, "frame": 295, "paused": false, "parked": false,
#   "fps": 60, "uptime_ms": 5420, "script_only": false, "can_shoot": true,
#   "window_w": 1280, "window_h": 720, "fullscreen": false, "focused": true, "offscreen": false
# }

# 4. Take a screenshot (1280x720 PNG)
tools/harness/gowc-harness shot -o /tmp/title.png
# {"ok":true,"path":"/tmp/title.png","width":1280,"height":720,"frame":310}

# 5. Pause, step exactly 10 ticks, press Cross, inspect game state
tools/harness/gowc-harness pause
# {"id":1,"ok":true,"paused":true,"parked":true,"tick":320,"frame":311}
tools/harness/gowc-harness step 10
# {"id":1,"ok":true,"tick":330,"frame":321,"parked":true}
tools/harness/gowc-harness resume
tools/harness/gowc-harness press cross --ticks 6 --wait
tools/harness/gowc-harness state

# 6. Stop cleanly
tools/harness/gowc-harness stop
# {"ok":true,"stopped":true,"port":28771}
```

### Snapshots: build the library

Saved snapshots under `build/harness/snapshots/` are git-ignored, so a fresh clone starts with none. Build the full GOW1 + GOW2 chapter library once from the checked-in `tools/harness/snapshots/library.json` (each snapshot is built playable with controls unlocked and realistic upgrades, then verified from a fresh title screen):

```sh
# Rebuild all GOW1 and GOW2 snapshots (launches and stops each game automatically)
tools/harness/gowc-harness snapshot rebuild

# Or rebuild one game or specific snapshots
tools/harness/gowc-harness snapshot rebuild --game gow1 --only athens olympus
```

Then jump straight into any chapter with `tools/harness/gowc-harness goto --snapshot athens` (or MCP `gowc_goto {snapshot: "athens"}`).

---

## Core concepts

### Ticks vs frames

- A **tick** is one `cellPadGetData(0, ...)` call by the game thread (`src/sdk/pad.cpp`). In normal play there is one tick per game frame. During level loads and movie playback the loop polls the pad thousands of times per rendered frame. `pause`, `step`, `game`-thread commands, and tick-based pad steps all run at ticks.
- A **frame** is one shown picture (an RSX flip in `src/platform/rsx/fifo.cpp`). `screenshot` and `wait --frames` / `wait --until-frame` count frames. During movies or loads, wait on **frames** rather than ticks.

### Pause and step semantics

- `pause` asks the game thread to park inside `harness::game_tick()` at its next tick. When launched with `--paused` (`GOWC_HARNESS_PAUSED=1`), the game thread increments `tick` to 1 and parks immediately before running its first pad read.
- While parked, `game`-thread commands (`game_state`, `poke`, `mem_write`, `call`, ...) run immediately on the game thread without advancing ticks. Audio is replaced with silence while `mute_paused` is 1 (the default).
- `step N` pauses if not already paused, lets `N` ticks execute, and parks again. A concurrent `pause` or `resume` from another connection cancels the remaining step budget cleanly instead of hanging.
- `screenshot` while paused temporarily unparks the game thread until the RSX presents one frame, reports the captured frame number (and uses it in the default filename `harness_shot_<frame>.bmp`), and re-parks. Even if `pause` arrives while a screenshot is in flight, the shot still completes without hanging. Expect `tick` to advance by a few ticks.
- `wait` requires the game to be running; calling it while paused fails with `"cannot wait while the game is paused"` unless the target is already reached. All command timeouts clamp at 24 hours (`86400000` ms).

### Pad scripts and PS3 button names

Pad scripts (`pad`, `press`, `hold`, `tap`) feed the fixed PS3 button map in `src/sdk/pad.cpp`. Player keyboard/controller remappings do not apply.

Syntax: semicolon-separated steps `N+M:input[,input...]` (hold inputs for `M` ticks starting `N` ticks from now; `+M` defaults to `1`). Prefix `N` with `f` to count shown frames or `t` for milliseconds.

- Buttons: `cross`, `circle`, `square`, `triangle`, `l1`, `r1`, `l2`, `r2`, `l3`, `r3`, `start`, `select`, `up`, `down`, `left`, `right` (Xbox aliases `a`, `b`, `x`, `y`, `lb`, `rb`, `menu`, `view` are also accepted).
- Sticks: full deflection `ls_up`, `ls_down`, `ls_left`, `ls_right`, `rs_up`, `rs_down`, `rs_left`, `rs_right`, or signed axis values `lx=-12000` (`lx`, `ly`, `rx`, `ry` in `-32768..32767`, positive Y is up).
- `input-mode --script-only` ignores physical keyboard and XInput controller input so stray desktop input cannot interfere. Harness-injected `pad`, `key`, and `xpad` inputs are still delivered. `input-mode --all` (`script_only: false`) re-enables real input even when `GOWC_SCRIPT_ONLY=1` was set at launch.

### Raw PC device input (`key` and `xpad`)

Unlike `pad` / `press` (which feed PS3 buttons after the PC binding layer), `key` and `xpad` inject raw keyboard keys and XInput-style controller state **before** `src/platform/input_bindings.cpp`, `src/platform/pc_menu.cpp`, and `src/gamesel/main_pc.cpp` (supported on Windows, Wine/Proton, and native Linux builds):

- **Flows through the full PC input stack**: player rebindings (`Bind.*` in `settings.ini`), the F1 Controls screen (navigation, key/pad capture, reset to defaults), button-icon auto-switching (`last_device()`), and `gamesel`'s menus (including Esc).
- **Works unfocused and in `script_only` mode**: physical devices remain gated by `!script_only` (and window focus for the real keyboard), while harness-injected `key` and `xpad` inputs are always delivered — including in off-screen `gamescope`. When the harness is off (`GOWC_HARNESS` unset), every hook is a no-op.
- **Keys**: accept key names (`F1`, `Enter`, `Space`, `Esc`, `Up`, `W`, `LShift`, `comma`, `semicolon`, …) or virtual-key codes (`#112`, `0x70`, `vk112`, or 2+ digit decimal `"112"`; single digits `"0"`..`"9"` are the digit keys `0x30`..`0x39`). Injecting `LShift` / `RShift` (or `LCtrl` / `LAlt`) also reports the generic `VK_SHIFT` / `VK_CONTROL` / `VK_MENU`, matching Windows `GetAsyncKeyState`.
- **XInput (`xpad`)**: accepts Xbox buttons (`a`, `b`, `x`, `y`, `lb`, `rb`, `ls`, `rs`, `menu`, `view`, `up`, `down`, `left`, `right`), triggers (`lt`, `rt`, `lt=0..255`, `rt=0..255`), and sticks (`ls_up/down/left/right`, `rs_*`, `lx=-32768..32767`, `ly`, `rx`, `ry`).
- **Timing**: both support persistent `hold` / `release` / `clear` (`set` for `xpad`), timed single `press` (`--ticks` or `--frames`), friendly `tap` sequences, and raw `[f|t]N[+M]:item[,item...];...` scripts (prefix `f` for shown frames, `t` for milliseconds).

### Big-endian memory and 32-bit pointers

Decompiled PS3 game structs keep their big-endian layout (`be<T>`, `bep<T>`). `peek` and `poke` default to big-endian; pass `--little` (CLI) or `endian: "little"` (wire/MCP) for plain native x64 variables. Type `ptr` reads or writes a 32-bit game pointer formatted as `"0x%08x"`. Both the executable and the game arena live below 4 GB, so every 32-bit game pointer is a valid zero-extended native address.

### Stable addresses per build

All three Windows executables link at a fixed image base (`0x10000000`) with ASLR disabled (`-Wl,--image-base,0x10000000 -Wl,--disable-dynamicbase -Wl,--disable-high-entropy-va`). Every global and function address stays the same across runs of the same build. `gowc-harness sym` resolves names and addresses from both Windows PE/COFF symbol tables and native Linux ELF64 `.symtab` tables.

### `fixed_step` for determinism

Passing `--fixed-step` at launch (`GOWC_FIXED_STEP=1`) or running `gowc-harness var fixed_step 1` makes each game frame step by its nominal `1/60` s regardless of real wall-clock duration. Enable it whenever you pause, step, or replay pad scripts.

### Frame rate: 30 FPS by default

Rendered runs (off-screen and `--visible`) are limited to **30 frames a second** (`GOWC_FPS_LIMIT=30`, run-time
variable `fps_limit`): a test needs no more pictures, and it halves the GPU work. The game keeps its normal speed:
- With `fixed_step`, each frame steps `60 / fps_limit` sixtieths of a second (2/60 at 30 FPS).
- Without it, the game's own adaptive step stretches each frame, as the PS3 did for late frames.
- While a game is loading (boot, level loads and area streaming, checkpoint reads), the limit is lifted, because
  loading advances once per frame. Measured on GOW1, level loads take the same time as at 60 FPS.

Use `launch --fps 60` (or `--fps 0`, the port's own 60 FPS pacing) for timing-sensitive tests: QTE windows,
button mashing, animation smoothness, or anything that should match what players see. You can also change it
live with `var fps_limit 0`. Headless runs (`--headless`) are never limited: the null renderer draws nothing.

### Sound: muted by default

Every runner launch sets `GOWC_MUTE=1`: no sound device is opened, so test runs never play through the speakers.
The audio clock keeps its pace, so `GOWC_WAVDUMP` (record the mix to a WAV file) and `GOWC_AUDIOLOG` still work.
The launcher (`gamesel`) skips its menu music too. Pass `launch --audio` (MCP `audio: true`, scenario
`"launch": {"audio": true}`) only when a human wants to listen.

### Three display modes

| Mode | CLI flag / MCP arg | Rendering | Window | Screenshots (`can_shoot`) | Use when |
|---|---|---|---|---|---|
| Off-screen (default) | *(none)* | Full D3D12. Linux: via Vulkan/vkd3d-proton inside `gamescope --backend headless` (`display`: `headless-gamescope`). Windows: in a window kept right of every monitor, never active (`GOWC_OFFSCREEN`, `display`: `offscreen-window`). 1280x720, or `--size WxH` | None on desktop | Yes (`true`) | Normal agent development and visual verification |
| Headless | `--headless` / `headless: true` | Null RSX backend (`GOWC_HEADLESS=1`), silent audio, no 60 FPS cap | None (Linux: Wine wrapped in headless `gamescope` or `xvfb-run`) | No (`false`) | Fast non-visual logic, memory, or smoke checks |
| Visible | `--visible` / `visible: true` | Full D3D12 directly on your desktop | Real window | Yes (`true`) | Watching a run live or taking over manually |

### Where files go

Everything the harness builds or writes stays under `build/harness/`:

| Path | Contents |
|---|---|
| `build/harness/cmake/` | CMake/Ninja build tree (`gow1.exe`, `gow2.exe`, `gamesel.exe`, upscaler DLLs) |
| `build/harness/run/<game>/` (or `run/<game>-<port>/` for ports other than `28771`) | Isolated per-port run directory: synced exe + DLLs, `gowc.ini` (`updates=off`), `settings.ini` (defaults to 1280x720 windowed, `VSync=0`), `userdata/` saves, `gowc.log`, `gowc_harness.json`, after a crash `gowc_crash.json` + `gowc_crash.dmp`, and earlier crashes in `crashes/` |
| `build/harness/prefix/` | Linux only: harness-owned Wine/Proton prefix (overridden by `$GOWC_HARNESS_PREFIX`) |
| `build/harness/logs/<game>-<port>.log` | Combined stdout and stderr of the launched process |
| `build/harness/shots/` | Default output directory for `gowc-harness shot` and temporary MCP shot files |
| `build/harness/snapshots/<game>/` | Saved game snapshots (`<name>.bin` full PS3 save-data image + `<name>.json` sidecar metadata) |
| `build/harness/benchmarks/` | Saved performance benchmark baselines (`<name>.json`, git-ignored) |
| `build/harness/scenarios/<slug>/` | Scenario `report.json` and captured PNGs |
| `build/harness/state-<port>.json` | Runner state file (PID, `proc_starttime` (Linux: start time in clock ticks; Windows: creation time), PGID (Linux), port, game, run_dir, log, prefix and proton (Linux), display) |

---

## Cookbook

### Getting into gameplay from the title screen (GOW1)

From GOW1's title screen (`flow_state: 3`), select New Game, pick difficulty, and skip through the intro movies. Because movies poll the pad thousands of times per frame, wait on **frames** while a movie plays:

```sh
tools/harness/gowc-harness launch gow1 --fixed-step
tools/harness/gowc-harness wait --frames 180
tools/harness/gowc-harness press cross --ticks 6 --wait     # New Game
tools/harness/gowc-harness wait --frames 30
tools/harness/gowc-harness press cross --ticks 6 --wait     # Difficulty
# Intro movies run for ~60 s; tap start/cross between frame waits until hero_present is true
tools/harness/gowc-harness wait --frames 120
tools/harness/gowc-harness press start --ticks 6
tools/harness/gowc-harness state                            # check movie_playing, flow_state_name, level ("Athn01B"), hero_present
```

### Going straight to a level, a cutscene, a menu or an effect

`goto` is the fast path: it loads a level from wherever the game is (title menu or play), waits until the game
reports `playable` by default (`--until ready|playable`; `ready` means in play, hero present, HUD settled, no
movie, nothing streaming, no fade over the picture; `playable` adds hero alive, controls unlocked, no info popup,
and no camera blend/fly-in), lets 3 more frames pass, and optionally warps the hero and saves a screenshot. A cold
jump takes 3-8 s; a level that is already loaded is not reloaded.

```sh
tools/harness/gowc-harness goto dest01 --shot /tmp/desert.png              # Desert of Lost Souls
tools/harness/gowc-harness goto athn04a --pos 1700 -406 -650 --shot /tmp/a.png
tools/harness/gowc-harness goto rhod10 --shot /tmp/rhod10.png              # GOW2: waits out opening fly-in
tools/harness/gowc-harness goto olymp01 --until ready --shot /tmp/o.png    # stop at ready (before fly-in ends)
tools/harness/gowc-harness goto                                            # stay; just wait until playable
tools/harness/gowc-harness raw movie_play name=d01mp01                     # GOW1 cutscene (menu or play)
tools/harness/gowc-harness raw movie_play name=colossuseye                 # GOW2 cutscene (menu or play)
tools/harness/gowc-harness pad "f2+4:cross"                                # skip FMV (see below)
tools/harness/gowc-harness raw button_icons mode=ps                        # PlayStation button prompts
```

MCP: `gowc_goto {level, pos?, until?, settle_frames?, screenshot?, save_path?}` does the same and returns the
screenshot inline. One chapter per GOW1 level: `athn01b` (Aegean Sea), `athn04a` (Athens), `dest01` (Desert),
`pand01a` (Pandora's Temple), `hdes01a` (Hades), `olymp01` (Olympus). Story movies: `a01mp01`..`a07mp05`,
`d01mp01`..`03`, `p00mp02`..`p06mp01`, `h01mp03`, `bonus01`..`25`, `semo01`..`13` (from `gow1.psarc /_movies`);
GOW2 has 43 movies in `gow2.psarc /_movies` (e.g. `colossuseye`, `introhud`, `atlastitanwar`, `endmovie`).

Skipping a movie: both movie players end a skippable FMV (`movie_stage == 11`, `movie_skippable == true`) when
**cross, circle, square or triangle is released** (not start), and poll the pad thousands of times a frame, so a
tick-timed press (`press cross --ticks 6`) is over before they look. `movie_run` / `movie_run2` also wait 15
frames (`skip_wait`) and ignore any button already held on entry (`stale`), so once `movie_stage == 11`, send a
frame-timed press starting a couple of frames in: `pad "f2+4:cross"`. `movie_play` makes the movie skippable by
default (`skippable=false` keeps the game's own rule: only a movie seen before). In GOW2, `var movie_skip 1`
(or `GOWC_MOVIE_SKIP=1`) is honoured live inside `movie_run2()` as well as when a movie starts. Note that GOW2's
New Game opening pre-buffers `IntroHUD` at `movie_stage == 10` while an in-engine cutscene plays: press `start` to
advance the in-engine sequence into `movie_stage == 11`, then `pad "f2+4:cross"` to skip the FMV.

`tools/harness/scenarios/gow1_tour.json` strings all of it together (six chapters, a cutscene per chapter skipped
back to play, the pause menu, Poseidon's Rage frame-stepped): about 66 s including launch.

### Saving and restoring game snapshots (`snapshot` / `goto --snapshot`)

`level_load` (`goto <level>`) jumps to a level cold: no items, no magic, no story flags. **Snapshots** capture the
game's own full PS3 save-data image (`0x14000` bytes / magic `0xcafebad1` in GOW1; `0xa000` bytes / magic `0xcafebad4`
in GOW2 — the exact `DATA*.BIN` format including trailing checksum) into `build/harness/snapshots/<game>/<name>.bin`
with a `<name>.json` sidecar (game, level, hero position/stats, date, notes). Restoring runs the game's loaded-save
path (`g_0053b124 = 1` in GOW1; `g_00577e1c = 1` in GOW2) directly from either the title menu (`flow_state 3`) or
mid-play (`flow_state 11/12/14`), so hero position, health, magic, items, camera, music, `GlobalData`/`LevelData`
script variables, and visited-level records all come back in ~0.2–6 s.

```sh
# Save the current gameplay point with notes
tools/harness/gowc-harness snapshot save athens --notes "Athens with Poseidon's Rage"

# List stored snapshots on disk (no running game required)
tools/harness/gowc-harness snapshot list --pretty

# Restore directly from title menu or mid-play (or via goto --snapshot)
tools/harness/gowc-harness snapshot load athens --shot /tmp/athens.png
tools/harness/gowc-harness goto --snapshot athens --pos 1700 -406 -650 --shot /tmp/a.png

# Rebuild the snapshot library from tools/harness/snapshots/library.json (launches, saves, verifies from fresh title, stops)
tools/harness/gowc-harness snapshot rebuild [--game gow1|gow2] [--only NAME ...]

# Delete a stored snapshot (no running game required; pass --game if name exists in both)
tools/harness/gowc-harness snapshot delete athens
```

MCP: `gowc_snapshot {action: "save"|"load"|"list"|"delete"|"rebuild", name?, game?, only?, notes?, screenshot?}` and
`gowc_goto {snapshot: "athens", screenshot: true}`. Scenarios: `{"snapshot": {"load": "athens"}}` (or `"save"`).

**Snapshot library (`tools/harness/snapshots/library.json`) notes:** Each snapshot definition records its level, entry
point, items, `hero_upgrade` weapon/magic tiers, stats, story `GlobalData` flags, and `faithful` notes:

- **Accurate:** active level and entry transform/camera/music, owned magics & weapons (`items_owned` / `hero_items`),
  blade and magic/sub-weapon upgrade levels via `hero_upgrade` (with weapon/magic WADs synced and matching the Power Up
  menu), Gorgon Eyes / Phoenix Feathers and resulting max health/magic, red orbs, and explicitly set `GlobalData` flags
  (when declared by the active level). Every snapshot is verified playable with unlocked controls and a non-black frame
  from a fresh title screen.
- **Not played through:** `GlobalData` flags declared by skipped intermediate levels (e.g. `cameFromA5C`, `DoorKey`,
  `ShesDeadJim`, `CaveShield`, `DoorOpen`) stay at their defaults, and intermediate chests/doors/encounters in skipped
  rooms have no visited-level records. Snapshots saved during genuine playthroughs (or real `DATA*.BIN` save files
  copied in as `<name>.bin`) preserve every flag and visited-level object verbatim.

### Starting directly in a level

**At launch (`--level` / `GOWC_START_LEVEL`):**

```sh
# GOW1 (level name must be 1..7 chars; optional GOWC_START_FROM selects the entry point from another level)
tools/harness/gowc-harness launch gow1 --level athn02a --fixed-step --env GOWC_START_FROM=athn01b

# GOW2 (level name 1..15 chars; GOWC_NO_LOAD=1 and GOWC_MOVIE_SKIP=1 avoid load menus and unskippable cutscenes)
tools/harness/gowc-harness launch gow2 --level pega10 --fixed-step --env GOWC_NO_LOAD=1 --env GOWC_MOVIE_SKIP=1
```

Then start a New Game from the title screen (`press cross`, confirm difficulty) — `GOWC_START_LEVEL` replaces the New Game starting WAD and unlocks controls on entry. See [HARNESS_ENV.md](HARNESS_ENV.md#gow1-level-names-from-k_wad_names-in-srcgow1platformmedia_filecpp) for the full level name lists.

**At run time (`level_load`):**

```sh
# GOW1: works in menu (flow_state 3) or playing (flow_state 11, hero alive); refuses while a movie plays;
# name must be 1..9 alnum/_ chars and a known GOW1 level WAD (not R_*); `from` overrides GOWC_START_FROM
tools/harness/gowc-harness raw level_load name=athn02a from=athn01b

# GOW2: works in menu (flow_state 3) or playing (flow_state 11, idle level queue); refuses while a movie plays;
# name must be 1..15 alnum/_ chars (not R_*), exist as /wad/<name>.wad_ps3, and be in GBL_Global unless force=true
tools/harness/gowc-harness raw level_load name=rhod15
tools/harness/gowc-harness raw level_load name=pega10 force=true
```

### Taking and comparing screenshots

```sh
# Save a full-resolution PNG (default path: build/harness/shots/shot_<utc>.png)
tools/harness/gowc-harness shot -o /tmp/before.png

# Keep the raw 32-bit BMP instead of converting
tools/harness/gowc-harness shot -o /tmp/before.bmp --bmp
```

Over MCP, `gowc_screenshot` returns an inline PNG downscaled to `max_width` (default 640 px) so vision models can inspect it directly, and optionally writes the full-resolution PNG to `save_path`.

To compare two PNGs (mean absolute per-channel difference in `[0.0, 1.0]`):

```sh
python3 -c '
import sys; sys.path.insert(0, "tools/harness")
from gowc_harness.scenario import compare_pngs
print(compare_pngs("/tmp/after.png", "/tmp/before.png"))
'
```

Or put a `"shot"` step with `"compare": {"to": "refs/expected.png", "max_diff": 0.02}` inside a scenario file (pass `GOWC_SCENARIO_UPDATE=1` to record missing reference images).

### Stepping frame by frame while holding buttons

```sh
tools/harness/gowc-harness input-mode --script-only
tools/harness/gowc-harness pause
tools/harness/gowc-harness pad "0+10:ls_up,r1"    # or: gowc-harness hold ls_up
tools/harness/gowc-harness step 1
tools/harness/gowc-harness shot -o /tmp/step1.png
tools/harness/gowc-harness step 1
tools/harness/gowc-harness shot -o /tmp/step2.png
tools/harness/gowc-harness release
tools/harness/gowc-harness resume
```

Reminder: each `shot` taken while paused lets a few ticks run until a frame flips, then parks again. If you need exact tick-by-tick state inspection without advancing extra ticks, inspect with `state` or `peek` while parked and take screenshots only at checkpoints. `press --wait`, `tap --wait`, and MCP `gowc_press` (with `wait=true`) also work while paused: they advance `ticks + 2` ticks via `step` when paused or `wait` when running.

### Testing PC controls, rebinding, button icons, and the launcher (`key` / `xpad`)

Use `key` and `xpad` (with `input-mode --script-only` so physical devices stay blocked) to exercise the F1 controls screen, `settings.ini` rebinding, keyboard/Xbox button-icon auto-switching, and `gamesel`:

```sh
# Isolate from physical keyboard/controller (injected key/xpad still delivered)
tools/harness/gowc-harness input-mode --script-only

# Open the F1 controls screen and rebind Cross (Key 1) from Space to G
tools/harness/gowc-harness key press F1 --ticks 6 --wait
tools/harness/gowc-harness shot -o /tmp/controls.png
tools/harness/gowc-harness key press Enter --ticks 4 --wait   # start key capture & release Enter
tools/harness/gowc-harness key press G --ticks 4 --wait       # binds Cross Key 1 -> G (saved in settings.ini)

# Reset to defaults via the F1 screen (6x Up wraps from Cross to Reset, 2x Enter confirms, Esc closes)
tools/harness/gowc-harness key tap "Up:3 wait:3 Up:3 wait:3 Up:3 wait:3 Up:3 wait:3 Up:3 wait:3 Up:3 wait:4 Enter:3 wait:4 Enter:3 wait:4 Esc:3" --wait

# Verify button-icon auto-switching between keyboard and Xbox
tools/harness/gowc-harness raw button_icons mode=auto
tools/harness/gowc-harness key press Enter --ticks 6 --wait   # keyboard input -> shown: "keyboard"
tools/harness/gowc-harness raw button_icons
tools/harness/gowc-harness xpad press down --ticks 6 --wait   # Xbox input -> shown: "xbox"
tools/harness/gowc-harness raw button_icons

# Navigate the gamesel launcher with frame-timed keyboard and Xbox inputs
tools/harness/gowc-harness launch gamesel
tools/harness/gowc-harness input-mode --script-only
tools/harness/gowc-harness wait --frames 45
tools/harness/gowc-harness key press Down --frames 3 --wait   # GOD OF WAR II + keyboard hints
tools/harness/gowc-harness xpad press down --frames 3 --wait  # Bonus Content + Xbox hints
tools/harness/gowc-harness xpad press a --frames 3 --wait     # open Bonus Content overlay
```

In scenarios, use `{"key": "F1", "ticks": 6, "wait": true}`, `{"key": {"script": "0+6:F1;f10+4:Down"}}`, `{"xpad": "a", "frames": 3, "wait": true}`, or `{"xpad": {"action": "hold", "buttons": ["a"], "lt": 200, "lx": 16000}}`.

### Reading and changing hero state

```sh
# Inspect hero position, health, magic, red orbs, flow state, camera, levels
tools/harness/gowc-harness state --pretty

# Set health, magic, and red orbs
tools/harness/gowc-harness hero --health 55 --magic 100 --red-orbs 1234

# Teleport hero (queued for the next hero frame)
tools/harness/gowc-harness warp 12.5 3.0 -40.0

# Game-specific extras via raw (e.g. rage, GOW1 hero_glide, GOW1/GOW2 creatures, GOW2 fill_all)
tools/harness/gowc-harness raw hero_set rage=100
tools/harness/gowc-harness raw hero_glide x=20 y=3 z=-30 frames=60
tools/harness/gowc-harness raw creatures limit=4 --pretty
```

### Finding a global or function and peeking or poking it

```sh
# Look up an exact symbol (plain, mangled, or unique demangled name)
tools/harness/gowc-harness sym g_0053aaa4
# {"ok":true,"name":"g_0053aaa4","addr":"0x106b03c0"}

# Substring search across demangled names
tools/harness/gowc-harness sym --find player_brain --limit 10

# Map a PS3 address from // @gow1 / // @gow2 tags to its native address
python3 tools/harness/gowc_harness/symbols.py build/harness/cmake/gow1.exe --tags src --ps3 gow1:0016670c

# Peek big-endian game data (default) or little-endian native data
tools/harness/gowc-harness peek g_0053aaa4 u32 --count 4
tools/harness/gowc-harness peek g_0053aaa4+0x5c f32        # hero magic in GOW1 (symbol+offset works everywhere)
tools/harness/gowc-harness peek 0x106b03c0 u32 --little

# Poke typed values or raw hex bytes (runs on game thread)
tools/harness/gowc-harness poke g_0053aaa4+0x5c f32 100.0
tools/harness/gowc-harness mem-read g_0053aaa4 16
tools/harness/gowc-harness mem-write g_0053aaa4+0x5c 42c80000
```

Addresses across the CLI (`peek`, `poke`, `mem-read`, `mem-write`, `call`, `sym --addr`), MCP tools, and scenario files all use the shared resolver in `symbols.py` and accept numeric addresses, bare symbol names, or `symbol+0xoffset` / `symbol-0xoffset` expressions.

### Calling a game function

```sh
# Call a native Windows x64 function on the game thread with up to 4 integer/pointer/symbol args
tools/harness/gowc-harness call <addr_or_symbol> 0x106b03c0 1 --ret u32
```

Supported `--ret` types: `u64` (default), `u32`, `f32`, `none`. Only integer/pointer arguments (up to 4) are passed; functions taking floating-point parameters cannot be called safely with `call`.

### Turning on logging switches at launch and reading output

Search the 174 `GOWC_*` environment variables and pass them via repeatable `--env` (`launch` strips inherited `GOWC_*` variables from the caller's shell so stray shell exports never leak into the game; only variables passed with `--env` / `env=` and the launch flags are set):

```sh
tools/harness/gowc-harness env --grep hit
tools/harness/gowc-harness launch gow1 --fixed-step --env GOWC_HITLOG=1 --env GOWC_FLOWLOG=30
```

Where the logs go:

- **`gowc::log` output** (platform, D3D12/RSX, audio, arena, harness): written to `build/harness/run/<game>/gowc.log` (or `build/harness/run/<game>-<port>/gowc.log` for non-default ports) and kept in a 2000-line in-memory ring readable live via `gowc-harness logs` (use `--since <next>` to poll incrementally, or `gowc-harness logs -f` to stream).
- **`stderr` and `stdout` output** (nearly all `GOWC_*` gameplay, combat, physics, script, and flow logs): written to `build/harness/logs/<game>-<port>.log`. Read it directly with `tail` or `grep`.

### Flipping run-time variables

```sh
tools/harness/gowc-harness var              # list all registered variables, current values, env names, help
tools/harness/gowc-harness var god          # read one
tools/harness/gowc-harness var god 1        # enable god mode live
tools/harness/gowc-harness var hero_log 30  # print hero state to stderr every 30 frames (0 to turn off)
```

### Reproducing a bug as a scenario and re-running it

Scenarios are JSONC files (`//` and `/* */` comments and trailing commas allowed) documented in [tools/harness/scenarios/README.md](../tools/harness/scenarios/README.md). `gowc-harness run` connects lazily, so scenarios with a `launch` block work without an already-running game.

```sh
# Validate syntax and schema without launching the game
python3 tools/harness/gowc_harness/scenario.py --validate-only tools/harness/scenarios/*.json

# Run a scenario via the CLI (report and PNGs go to build/harness/scenarios/<slug>/)
tools/harness/gowc-harness run tools/harness/scenarios/smoke_gow1.json

# Override scenario variables and output directory from the CLI
tools/harness/gowc-harness run tools/harness/scenarios/ultrawide_gow1.json --set size=5120x1440 --out-dir /tmp/uw

# Run multiple scenarios in parallel on per-scenario ports with aggregate report.json + report.md
tools/harness/gowc-harness suite tools/harness/scenarios/smoke_gow1.json tools/harness/scenarios/screenshot_title.json --parallel 2 --base-port 28805

# Record a frame-accurate PNG sequence (and MP4 when ffmpeg is on PATH)
tools/harness/gowc-harness record --frames 60 --every 1 --out /tmp/clip --mp4
```

Included examples under `tools/harness/scenarios/`:

- `smoke_gow1.json`, `smoke_gow2.json` — launch headless, verify `info`/`status`, round-trip a setting and a variable, and stop.
- `input_pause_step.json` — attach, pause, step, press a button while paused, verify ticks advance, and resume in `finally`.
- `screenshot_title.json` — launch with rendering, poll `status.can_shoot`, wait for frames, capture a PNG, and stop.
- `memory_peek.json` — attach to GOW1, peek `g_0053aaa4` via symbol resolution, and check raw memory reads.
- `gow1_new_game.json` — launch GOW1 with `fixed_step`, navigate the title screen into New Game, skip intro movies with frame waits, verify gameplay (`hero_health > 0`), capture a screenshot, and stop.
- `gow1_tour.json` — launch GOW1, `level_load` through all six chapters from the title menu, play each chapter's story movie with `movie_play` and skip it, open the pause menu, cast Poseidon's Rage while frame-stepping, with a screenshot at every stop (~66 s).
- `ultrawide_gow1.json`, `ultrawide_gow2.json` — parameterized ultrawide sets (`vars.size` defaults to `3440x1440`; pass `--set size=5120x1440` for 32:9, and `--set all_chapters=false` on GOW1 for the 2-chapter subset). Launch with `size`, set `AspectRatio=Auto`, and shoot titles, gameplay, the Power Up menu and cutscenes with `size` and `not_black` checks (`AspectRatio` is skipped on builds without it).
- `gow1_step_walk.json` — attach to GOW1 in gameplay, pause, save `hero_pos`, step 60 ticks holding `ls_up`, verify `hero_pos` moved, and resume in `finally`.

### The edit-build-run loop

```sh
# 1. Edit C++ under src/
# 2. Rebuild the changed target(s) (~15-20 s for all three; less for one incremental edit)
tools/harness/build/build.sh gow1
# 3. Stop any old instance, launch the new build, and verify
tools/harness/gowc-harness stop
tools/harness/gowc-harness launch gow1 --fixed-step
tools/harness/gowc-harness run path/to/repro.json
tools/harness/gowc-harness stop
```

`launch` copies the freshly built exe from `build/harness/cmake/` into the port's run directory (`build/harness/run/<game>/` for port `28771`, `build/harness/run/<game>-<port>/` otherwise) whenever its size or mtime changed.

### Debugging a crash

With the harness on (every `launch`), or with `GOWC_CRASHDUMP=1` in any run, a crash of `gow1.exe`, `gow2.exe`, `gamesel.exe`, or native Linux `gow1`/`gow2` writes a report beside the binary, in the port's run folder (`src/platform/crash_report.cpp`, PC harness):

- `gowc_crash.json`: the exception/signal (code, name, faulting address as module+offset; for an access violation or `SIGSEGV`, `read`/`write`/`execute` and the target address), the crashing thread (id, name, whether it is the main thread), its registers, its stack unwound from the exception/signal context as module+offset, other return addresses found on the stack (useful when the unwind is cut short), the harness tick and frame, the last 50 log lines and the last 30 harness commands (`running` marks a command that never answered: often the one that crashed), plus the binary's identity (PE base/timestamp/size on Windows; ELF base, GNU build-id, and file size on Linux);
- `gowc_crash.dmp` (Windows/Proton): a minidump (thread stacks and the memory they point to; `GOWC_CRASHDUMP=full` for all memory) for a debugger, when the JSON is not enough.

The game then ends itself with the exception code (Windows) or `128 + signal` (Linux) as its exit code (no crash dialog or debugger left hanging), and `gowc.log` gets `[crash] report written to <path>` after the usual `[exit]` trace. The report is written from fixed buffers without heap allocation or game code, so it works in a corrupted process. Without the harness and without `GOWC_CRASHDUMP`, nothing is written and the crash path is unchanged.

`running`, `status` (and any CLI or MCP command that finds the game gone) report the crash: `"crashed": true`, `"crash": "EXCEPTION_ACCESS_VIOLATION (0xc0000005) reading 0x10 (null pointer (+offset)) at gow1.exe+0x34fff4"`, `"crash_report": "<path>"`. They keep doing so until the next `stop` or `launch`. `crash` (MCP `gowc_crash`) reads the latest report of the port's run folder and names every frame. It gives the function and offset from the exe's COFF symbols, the function's PS3 address tag (`@gow1 0016670c`, from the `// @gow1` source comments) and, when binutils `addr2line` (or `llvm-addr2line`, or `$GOWC_ADDR2LINE`) is installed, the source line and the inlined calls from the exe's DWARF:

```sh
tools/harness/gowc-harness raw crash_test kind=read     # crash the game thread on purpose (read|write|div0|null_call)
tools/harness/gowc-harness running                      # {"running": false, "crashed": true, "crash": "...", "crash_report": "..."}
tools/harness/gowc-harness crash --text                 # compact summary (default: JSON with every field)
```

```text
gow1 crashed: EXCEPTION_ACCESS_VIOLATION (0xc0000005) reading 0x10 (null pointer (+offset))
  at gow1.exe+0x34fff4  gowc::platform::crash_report::(anonymous namespace)::cmd_crash_test+0x2c4  src/platform/crash_report.cpp:571
  thread 344 (main), tick 2487 frame 5676, after 1.8 s, 2026-12-13T17:27:25.114Z
  report .../build/harness/run/gow1-28801/gowc_crash.json
  minidump .../build/harness/run/gow1-28801/gowc_crash.dmp
  symbols from .../build/harness/run/gow1-28801/gow1.exe
stack (unwound from the exception context):
  #0 gow1.exe+0x34fff4  gowc::platform::crash_report::(anonymous namespace)::cmd_crash_test+0x2c4  src/platform/crash_report.cpp:571
  #1 gow1.exe+0x2fc25b  gowc::harness::(anonymous namespace)::drain_game_queue_locked+0x16b  src/platform/harness/harness.cpp:296
       in inlined gowc::harness::(anonymous namespace)::execute_game_task (src/platform/harness/harness.cpp:277)
  #2 gow1.exe+0x2fbf80  gowc::harness::game_tick+0x70  src/platform/harness/harness.cpp:435
  #3 gow1.exe+0x3263a3  cellPadGetData+0xc3  [@sdk cellPadGetData]  src/sdk/pad.cpp:307
  #4 gow1.exe+0x5262c  gowc::media::pads_update+0x25c  [@gow1 001c10c0, @gow2 002b5994]  src/engine/platform/pads.cpp:153
  ...
last harness commands (5, oldest first; 'running' = no reply yet):
  #5 tick 2486 frame 5675 running: {"id":1,"cmd":"crash_test","kind":"read"}
log tail (last 6 lines):
  [crash] crash_test read: crashing the game thread on purpose
```

- `crash REPORT.json` reads any report, for example one a user attached to an issue. `--exe PATH` takes symbols from another exe. Give it the exe of the same build: `exe_matches_crash` (and a warning in `--text`) compares the report's PE timestamp and image size with the file. A release exe has COFF symbols but no DWARF, so its frames get names and PS3 tags but no source lines.
- `launch` moves an earlier report into `run/<game>[-<port>]/crashes/<time>-pid<pid>/` together with a hard link to the exe that crashed, so it can still be symbolized after a rebuild (the newest 10 are kept). `crash` without a file falls back to the newest archived report and marks it `(archived: an earlier run's crash)`.
- The `[exit]` trace in `gowc.log` (`src/platform/exit_trace.cpp`) is still written on every crash, with or without the harness. Resolve one of its `gow1.exe+0xOFFSET` frames by hand with `tools/harness/gowc-harness sym --addr 0x234567 --exe build/harness/cmake/gow1.exe`, or `python3 tools/harness/gowc_harness/symbols.py build/harness/cmake/gow1.exe --addr gow1.exe+0x234567`.

### Running two instances side by side

Two instances (different games or two copies of the same game) can run side by side on different ports. For any port other than the default `28771`, `runner.py` gives the instance its own run directory (`build/harness/run/<game>-<port>/` with its own `gowc.log`, `gowc_harness.json`, `settings.ini`, and `userdata/`), its own state file (`build/harness/state-<port>.json`), and its own log (`build/harness/logs/<game>-<port>.log`).

`runner.stop` checks whether another live tracked instance is using the same Wine prefix before running `wineserver -k` or sweeping prefix processes, so stopping one port leaves the other running even when both share `build/harness/prefix/`. (Pass `GOWC_HARNESS_PREFIX` if you also want separate Wine prefixes.)

```sh
# Launch two instances on different ports (can be gow1 + gow2, or two copies of gow1)
tools/harness/gowc-harness --port 28771 launch gow1 --fixed-step
tools/harness/gowc-harness --port 28772 launch gow2 --fixed-step

# Drive each port independently
tools/harness/gowc-harness --port 28771 state
tools/harness/gowc-harness --port 28772 state

# Stop each instance cleanly when done
tools/harness/gowc-harness --port 28771 stop
tools/harness/gowc-harness --port 28772 stop
```

### Checking performance

`gowc-harness benchmark` (MCP `gowc_benchmark`) runs a fixed list of scenes (`tools/harness/benchmarks/default.json` by default: GOW1 Athens, Desert sandstorm, Pandora's Temple haze, Hades, Poseidon's Rage cast via injected input, and GOW2 Rhodes) under controlled conditions so you can verify whether a change made the game slower:

- **Fixed conditions:** off-screen at a fixed resolution (`--size 1280x720`), audio muted (`GOWC_MUTE=1`), deterministic `1/60` s simulation steps (`GOWC_FIXED_STEP=1`), real input ignored (`GOWC_SCRIPT_ONLY=1`), synchronous shader compilation (`GOWC_SYNC_SHADERS=1`) during a discarded warm-up window, and all software/DXGI frame pacing turned off (`fps=0`, `GOWC_NO_VSYNC=1`, `GOWC_FPS_CAP=0`, `VSync=0`, `UnlockedFPS=0`). Under headless `gamescope` + Proton and on Windows without VSync, this lets the games run uncapped so wall-clock frame time reflects real throughput rather than 30/60 FPS pacing.
- **Four per-frame timings** kept in a 4096-frame ring inside the harness core (`src/platform/harness/frame_stats.cpp`, completely off unless `GOWC_HARNESS` is set) and queried via `frame_stats {frames?, reset?, hitch_ms?}`:
  - `frame_ms`: flip-to-flip wall interval (`steady_clock`), plus hitch count above `hitch_ms` (default `33.333` ms).
  - `game_ms`: active game-thread time per frame (wall time between `game_tick()` calls minus blocking waits in `sys_semaphore_wait`, `gcm::wait_briefly`, and `sys_timer_usleep`, avoiding Wine/Proton's 10 ms `GetThreadTimes` quantization).
  - `rsx_ms`: active RSX/render-thread CPU time per frame (frame interval minus FIFO idle, semaphore/hole wait, pacing wait, and D3D12 GPU fence wait).
  - `gpu_ms`: hardware GPU execution time per frame from D3D12 timestamp queries (`D3D12_QUERY_HEAP_TYPE_TIMESTAMP` read back after each slot's fence completes; null/empty on the headless null backend).
- **Snapshots with automatic fallback:** scenes prefer saved snapshots (`goto --snapshot`) when present in `build/harness/snapshots/` and fall back to `level_load` on a fresh clone (noted in the output and JSON).
- **Noise check & verdict:** each scene is measured across `--repeat` windows (default `3`), reporting the repeat-to-repeat spread (`(max - min) / median * 100%`) alongside `median` and `p95` deltas. `--compare NAME` exits non-zero (`1`) when any scene's median `frame_ms` regresses by more than `--threshold` (default `5%`) and flags noisy runs or busy host load averages.

```sh
# 1. Record a baseline on main (saved to git-ignored build/harness/benchmarks/main.json)
tools/harness/gowc-harness benchmark --save-baseline main

# 2. Rebuild with your change and compare (exits 1 if any scene regresses > 5%)
tools/harness/gowc-harness build gow1 gow2
tools/harness/gowc-harness benchmark --compare main

# Quick subset or custom threshold / JSON output
tools/harness/gowc-harness benchmark --scene gow1_athens,gow2_rhodes --frames 120 --repeat 3 --compare main --threshold 5 --json

# Self-test regression detection by injecting a 2 ms busy-wait per frame (bench_spin_us var)
tools/harness/gowc-harness benchmark --compare main --spin-us 2000
```

Saved baselines live in git-ignored `build/harness/benchmarks/<name>.json` and include environment metadata (git commit, exe SHA-256 hashes, OS, CPU/load average, GPU/driver, Proton build, display mode, and window size). List saved baselines with `gowc-harness benchmark --list-baselines`.

---

## Reference

### CLI subcommands (`tools/harness/gowc-harness`)

Global flags (accepted before or after the subcommand):

- `--host HOST` (default `127.0.0.1`)
- `--port PORT` (default `$GOWC_HARNESS_PORT` or `28771`)
- `--timeout SECONDS` (default `30.0`)
- `--pretty` (indented JSON output)

Exit codes: `0` success, `1` runtime or protocol failure, `2` usage or missing-module error.

| Subcommand | Arguments & flags | What it does |
|---|---|---|
| `raw` | `CMD [key=value ...] [--json JSON]` | Send any raw protocol command (values parsed as JSON when valid, else strings) |
| `ping` | | Connectivity check (`pong: true`) |
| `info` | | Query `protocol`, `game`, `pid`, `port`, `exe`, `cwd`, `headless` |
| `status` | | Query `tick`, `frame`, `paused`, `parked`, `fps`, `uptime_ms`, `script_only`, `can_shoot`, window fields |
| `help-commands` | | List all commands registered by the running game (`help`) |
| `pause` | `[--timeout-ms MS]` | Pause and park the game thread at its next tick |
| `resume` | | Resume a paused game |
| `step` | `[TICKS] [--timeout-ms MS]` | Advance `TICKS` (default `1`; `0` pauses and parks) while paused |
| `wait` | `(--ticks N \| --frames N \| --until-tick N \| --until-frame N) [--timeout-ms MS]` | Wait while running until the tick or frame target is reached |
| `shot` | `[-o HOST_PATH] [--png \| --bmp] [--timeout-ms MS]` | Capture next shown frame (default: `build/harness/shots/shot_<utc>.png`) |
| `press` | `BUTTON[,BUTTON...] [--ticks N] [--wait]` | Append `0+N:buttons` (default `N=6`); `--wait` advances `N+2` ticks (`step` when paused, `wait` when running) |
| `hold` | `BUTTON[,BUTTON...]` | Append a long hold (`9999999` ticks) until `release` |
| `release` | | Clear all active harness pad inputs (`pad_clear`) |
| `pad` | `SCRIPT [--append]` | Send a raw `GOWC_PADSCRIPT` string |
| `tap` | `ITEM [ITEM ...] [--default-ticks N] [--append] [--wait]` | Compile friendly sequence (`cross wait:30 ls_up:120`) into a pad script; `--wait` advances `total_ticks+2` ticks (`step` or `wait`) |
| `input-mode` | `--script-only \| --all` | Ignore or allow real keyboard and controller input (injected `pad`/`key`/`xpad` still delivered) |
| `key` | `(press\|hold\|release\|clear\|script\|tap\|state) [KEY\|SCRIPT ...] [--ticks N \| --frames N] [--delay N] [--default-ticks N \| --default-frames N] [--append] [--wait]` | Inject raw Windows keyboard input before PC bindings and the F1 menu |
| `xpad` | `(press\|hold\|set\|release\|clear\|script\|tap\|state) [INPUT\|SCRIPT ...] [--lt N] [--rt N] [--lx N] [--ly N] [--rx N] [--ry N] [--ticks N \| --frames N] [--delay N] [--default-ticks N \| --default-frames N] [--append] [--wait]` | Inject raw XInput controller state before PC bindings and the F1 menu |
| `settings` | `[NAME [VALUE]]` | Read all settings, read one setting, or update and save one setting |
| `var` | `[NAME [VALUE]]` | List all variables, read one variable, or set an integer variable |
| `mem-read` | `ADDR LEN [--out FILE] [--exe PATH]` | Read raw bytes (`0..65536`) as hex, or save binary to `--out` (`ADDR` accepts `symbol[+/-offset]`) |
| `mem-write` | `ADDR HEX\|@FILE [--exe PATH]` | Write raw bytes from hex or a binary file on the game thread (`ADDR` accepts `symbol[+/-offset]`) |
| `peek` | `ADDR TYPE [--count N] [--little] [--exe PATH]` | Read typed values (`u8`..`f64`, `ptr`, `cstr`); big-endian by default (`ADDR` accepts `symbol[+/-offset]`) |
| `poke` | `ADDR TYPE VALUE [VALUE ...] [--little] [--exe PATH]` | Write typed values on the game thread; big-endian by default (`ADDR` and `ptr` values accept `symbol[+/-offset]`) |
| `call` | `ADDR [ARG ...] [--ret u64\|u32\|f32\|none] [--exe PATH]` | Invoke a native x64 function on the game thread (up to 4 args; `ADDR` and args accept `symbol[+/-offset]`) |
| `logs` | `[--since N] [--max N] [-f]` | Fetch recent `gowc.log` lines as JSON, or `-f` to poll and stream plain text |
| `state` | | Query `game_state` |
| `warp` | `X Y Z` | Call `hero_warp` to teleport the hero |
| `hero` | `[--health F] [--magic F] [--red-orbs N]` | Call `hero_set` (at least one option required) |
| `upgrade` | `[--blades N] [--lightning\|--poseidon N] [--medusa\|--euryale N] [--thunderbolt\|--zeus N] [--raise-dead\|--hades N] [--berserk\|--artemis N] [--cronos\|--electric N] [--typhon\|--wind N] [--atlas\|--earth N] [--spear\|--bone N] [--hammer N] [--olympus N]` | Call `hero_upgrade` with 0-based weapon/magic upgrade levels (`blades 0..5`, magics/sub-weapons `0..2`) |
| `goto` | `[LEVEL] [--snapshot NAME] [--pos X Y Z] [--from L] [--until ready\|playable] [--settle FRAMES=3] [--shot PNG] [--wait-timeout S=120]` | `level_load` (unless already there) or `snapshot_load` (`--snapshot`), wait for `playable` (default, falls back to `ready`) or `ready`, settle, optional warp and PNG; fails at once when paused. Replies `load_s`, `total_s`, `state`, `shot?` |
| `snapshot` | `(save NAME \| load NAME \| list \| delete NAME \| rebuild) [--game gow1\|gow2] [--only NAME ...] [--notes TEXT] [--settle FRAMES=3] [--shot PNG] [--shots-dir DIR] [--headless] [--wait-timeout S=120] [--launch-timeout S=180]` | Save, restore, list, delete, or rebuild full saved-game snapshots under `build/harness/snapshots/<game>/` (`list` and `delete` work offline; `rebuild` launches, builds from `tools/harness/snapshots/library.json`, verifies from fresh title, and stops) |
| `window` | `[--width W] [--height H] [--fullscreen 0\|1]` | Query or change window size and fullscreen state |
| `quit` | `[--code N]` | Ask the game to exit cleanly (default `0`) |
| `build` | `[TARGET ...] [--native] [-j JOBS] [-v]` | Build CMake targets (default `gow1`), or native Linux ELF binaries via `tools/linux/build_linux.py` when `--native` / `GOWC_HARNESS_NATIVE=1` is set |
| `launch` | `[gow1\|gow2\|gamesel] [--native] [--level L] [--env K=V] [--headless] [--visible] [--paused] [--fixed-step] [--fps N=30] [--audio] [--size WxH] [--no-wait] [--launch-timeout S]` | Deploy and launch a game via `runner.launch` (`--native` runs `build/linux/<game>` directly without Wine/Proton; `--fps 0`: the game's own 60 FPS; headless runs are never limited; `--size 3440x1440` sets the off-screen output and the game window, default 1280x720) |
| `stop` | `[--force]` | Stop the instance tracked on `--port` via `runner.stop` |
| `running` | | Show runner state (`alive`, `responding`, paths) for `--port`; a crashed instance: `crashed`, `crash`, `crash_report` |
| `crash` | `[REPORT.json] [--game G] [--exe PATH] [--text] [--log-lines N] [--no-lines]` | Symbolized summary of the latest crash report of `--port` (see [Debugging a crash](#debugging-a-crash)) |
| `sym` | `(NAME \| --find TEXT \| --addr ADDR) [--limit N] [--exe PATH]` | Resolve a symbol, search symbols, or find nearest symbol for an address (`--addr` accepts `symbol[+/-offset]`) |
| `run` | `SCENARIO.json [--set K=V ...] [--out-dir DIR]` | Execute a scenario file via `scenario.run_file` with optional variable and output-directory overrides (connects lazily so `launch` blocks work) |
| `suite` | `[PATH_OR_DIR ...] [--parallel N=1] [--base-port P] [--set K=V ...] [--out-dir DIR]` | Run multiple scenarios on per-scenario ports (`P + i`), stopping all instances on finish or Ctrl-C; writes aggregate `report.json` and `report.md` (non-zero exit on failure) |
| `record` | `--frames N [--every K=1] [--out DIR] [--mp4] [--fps FPS] [--timeout-ms MS]` | Capture a frame-accurate PNG sequence every `K` frames over `N` frames (pauses and steps, then restores pause state); `--mp4` encodes `recording.mp4` via `ffmpeg` when on `PATH` |
| `benchmark` | `[--scenes FILE] [--scene ID] [--frames N] [--warmup N] [--repeat R=3] [--save-baseline NAME \| --compare NAME \| --list-baselines] [--threshold PCT=5] [--size WxH=1280x720] [--hitch-ms MS] [--spin-us US] [--out FILE] [--json]` | Run fixed off-screen benchmark scenes uncapped, save a baseline in `build/harness/benchmarks/`, or compare against one with noise spread and non-zero exit on regression (see [Checking performance](#checking-performance)) |
| `env` | `[--grep TEXT]` | Search `tools/harness/env_catalog.json` |
| `doctor` | `[--json] [--live] [--live-port PORT] [--live-timeout S]` | Check host setup for building, launching, and testing (readable text by default; `--json` for agents; `--live` does a headless `gow1` launch/ping/stop smoke test) |

### MCP tools (`tools/harness/gowc-harness-mcp`, server name `gowc-harness`)

The MCP server connects to `--host` (default `127.0.0.1`) and `--port` (default `$GOWC_HARNESS_PORT` or `28771`). In the JSON schemas, address fields (`addr`, `gowc_call.args`), `gowc_settings.value`, and `gowc_poke.values` are strings so strict schema validators accept hex strings and `symbol[+/-offset]` expressions; plain numbers are also accepted at run time.

| Tool | Arguments | What it does |
|---|---|---|
| `gowc_build` | `targets?` (`["gow1"]`), `native?` (`false`), `jobs?`, `verbose?` | Build target(s) (`gow1`, `gow2`, `gamesel`; `native: true` builds Linux ELF `gow1`/`gow2`) |
| `gowc_launch` | `game?` (`"gow1"`), `native?` (`false`), `level?`, `env?`, `headless?`, `visible?`, `paused?`, `fixed_step?`, `fps?` (`30`; `0`: 60 FPS), `audio?` (`false`: muted), `size?` (`"WxH"`, default `1280x720`), `timeout?` (`180`) | Deploy, launch, and wait for harness ready |
| `gowc_stop` | `force?` (`false`) | Stop the launched instance on this port |
| `gowc_running` | | Query runner state for this port (a crashed instance: `crashed`, `crash`, `crash_report`) |
| `gowc_crash` | `report?`, `game?`, `exe?`, `log_lines?` (`20`), `text_only?` | Symbolized latest crash report of this port (frames with function, PS3 tag, source line; commands; log tail; `text` summary) |
| `gowc_status` | | Merged `info` + `status` from the live game |
| `gowc_pause` | `timeout_ms?` (`5000`) | Request pause and wait to park |
| `gowc_resume` | | Unpause the game thread |
| `gowc_step` | `ticks?` (`1`, min `1`), `timeout_ms?` (`10000`) | Pause if needed and advance `ticks` ticks |
| `gowc_wait` | one of `ticks`, `frames`, `until_tick`, `until_frame`; `timeout_ms?` (`30000`) | Wait while running until target is reached |
| `gowc_screenshot` | `max_width?` (`640`), `save_path?`, `timeout_ms?` (`5000`) | Return inline downscaled PNG + JSON metadata; optional full-res PNG to `save_path` |
| `gowc_press` | `buttons` (array, required), `ticks?` (`6`), `wait?` (`true`), `append?` (`true`) | Queue `0+<ticks>:<buttons>` (`append: true` by default); when `wait: true`, advance `ticks + 2` ticks (`step` when paused, `wait` when running) |
| `gowc_pad` | `script` (required), `append?` (`false`) | Queue a raw pad script |
| `gowc_pad_clear` | | Clear all active harness pad steps |
| `gowc_input_mode` | `script_only` (bool, required) | Toggle ignoring real keyboard/controller input (injected `pad`/`key`/`xpad` still delivered) |
| `gowc_key` | `action?` (`press`/`hold`/`release`/`clear`/`script`/`state`), `keys?` (array), `script?`, `ticks?`, `frames?`, `delay?`, `append?`, `wait?` (`true` for `press`) | Inject raw Windows keyboard input before PC bindings and the F1 controls screen |
| `gowc_xpad` | `action?` (`press`/`hold`/`set`/`release`/`clear`/`script`/`state`), `buttons?` (array), `lt?`, `rt?`, `lx?`, `ly?`, `rx?`, `ry?`, `script?`, `ticks?`, `frames?`, `delay?`, `append?`, `wait?` (`true` for `press`) | Inject raw XInput controller state before PC bindings and the F1 controls screen |
| `gowc_settings` | `name?`, `value?` (string in schema) | Read all settings, read one, or set and save one |
| `gowc_var` | `name?`, `value?` (int) | List all variables, read one, or set one |
| `gowc_game_state` | `timeout_ms?` | Query `game_state` |
| `gowc_goto` | `level?`, `snapshot?`, `pos?` (`[x,y,z]`), `from?`, `until?` (`"ready"\|"playable"`, default `"playable"`), `settle_frames?` (`3`), `screenshot?` (`true`), `max_width?`, `save_path?`, `timeout?` (`120`) | Same as CLI `goto`; loads a level or saved snapshot and returns a JSON summary and the screenshot inline |
| `gowc_snapshot` | `action` (`"save"\|"load"\|"list"\|"delete"\|"rebuild"`, required), `name?`, `game?` (`"gow1"\|"gow2"`), `only?` (`["athens", ...]`), `notes?`, `pos?`, `settle_frames?` (`3`), `screenshot?` (`false`), `max_width?`, `save_path?`, `shots_dir?`, `headless?`, `timeout?` (`120`), `launch_timeout?` (`180`) | Save, load, list, delete, or rebuild full saved-game snapshots under `build/harness/snapshots/<game>/` |
| `gowc_hero_warp` | `x`, `y`, `z`, `timeout_ms?` | Teleport hero (`hero_warp`) |
| `gowc_hero_set` | `health?`, `magic?`, `red_orbs?`, `timeout_ms?` | Modify hero stats (`hero_set`) |
| `gowc_hero_upgrade` | `blades?`, `lightning?`/`poseidon?`, `medusa?`/`euryale?`, `thunderbolt?`/`zeus?`, `raise_dead?`/`hades?`, `berserk?`/`artemis?`, `cronos?`/`electric?`, `typhon?`/`wind?`, `atlas?`/`earth?`, `spear?`/`bone?`, `hammer?`, `olympus?`, `timeout_ms?` | Set 0-based weapon and magic upgrade levels (`hero_upgrade`, triggering WAD sync) |
| `gowc_mem_read` | `addr` (string: hex/decimal/`symbol[+/-offset]`), `len` (`1..65536`) | Read raw memory bytes as hex |
| `gowc_mem_write` | `addr` (string), `hex`, `timeout_ms?` | Write raw hex bytes on game thread |
| `gowc_peek` | `addr` (string), `type`, `count?` (`1`), `endian?` (`"big"`) | Read typed values from memory |
| `gowc_poke` | `addr` (string), `type`, `values` (array of strings in schema), `endian?` (`"big"`), `timeout_ms?` | Write typed values on game thread |
| `gowc_call` | `addr` (string), `args?` (array of up to 4 strings), `ret?` (`"u64"`), `timeout_ms?` | Invoke a native x64 function on game thread |
| `gowc_symbol` | one of `name`, `find`, `addr` (string); `limit?` (`50`), `exe?` | Look up, search, or reverse-resolve COFF symbols |
| `gowc_log_tail` | `since?`, `max?` (`200`) | Read recent `gowc.log` lines from memory |
| `gowc_command` | `cmd` (required), `args?` (object) | Send any raw harness command (`window`, `quit`, or game-specific commands) |
| `gowc_help` | | List every command registered by the running game |
| `gowc_scenario` | `path` (required), `vars?` (object), `out_dir?` | Run a scenario JSON file with optional variable/output overrides and return pass/fail + log |
| `gowc_suite` | `paths?`, `parallel?` (`1`), `base_port?`, `vars?`, `out_dir?` | Run a scenario suite on per-scenario ports and return aggregate summary + `report.json`/`report.md` paths |
| `gowc_record` | `frames` (required), `every?` (`1`), `out_dir?`, `mp4?` (`false`), `fps?`, `timeout_ms?` | Capture a frame-accurate PNG sequence (and optional MP4 via `ffmpeg`) and return frame/MP4 paths |
| `gowc_benchmark` | `scenes?`, `only?`, `frames?`, `warmup?`, `repeat?` (`3`), `save_baseline?`, `compare?`, `list_baselines?`, `threshold?` (`5.0`), `size?` (`"1280x720"`), `hitch_ms?` (`33.333`), `spin_us?` | Run off-screen performance benchmark scenes, save a baseline, or compare against one with noise spread and regression verdict |
| `gowc_env_catalog` | `grep?` | Search `tools/harness/env_catalog.json` |
| `gowc_doctor` | `live?` (`false`), `live_port?`, `timeout?` (`180`) | Check host prerequisites (Python, repo, platform toolchain/runtime, PS3 game copy, built exes, disk space, port, ffmpeg, `.mcp.json`) and optionally run a headless `gow1` smoke launch |

### Core commands (all builds: `gow1`, `gow2`, `gamesel`)

Implemented in `src/platform/harness/commands.cpp`. Core commands validate argument types strictly (for example, a non-numeric `ticks` fails with `ticks must be a number` instead of falling back to the default) and clamp timeouts to 24 hours (`86400000` ms). See [AGENT_HARNESS_PROTOCOL.md](AGENT_HARNESS_PROTOCOL.md#3-core-commands-both-games-and-the-launcher) for exact wire types and semantics.

| Command | Thread | Arguments | Key result fields |
|---|---|---|---|
| `ping` | any | | `pong: true` |
| `help` | any | | `commands: [{name, where, help}]` |
| `info` | any | | `protocol`, `game`, `pid`, `port`, `exe`, `cwd`, `headless` |
| `status` | any | | `tick`, `frame`, `paused`, `parked`, `fps`, `uptime_ms`, `script_only`, `can_shoot`, `window_w`, `window_h`, `fullscreen`, `focused` |
| `frame_stats` | any | `frames=0`, `reset=false`, `hitch_ms=33.333` | `frame`, `ring_capacity`, `count`, `hitch_ms`, `hitches`, `fps`, and `{count, min, mean, median, p95, p99, max}` for `frame_ms`, `game_ms`, `rsx_ms`, `gpu_ms` (`reset: true` clears the ring) |
| `pause` | any | `timeout_ms=5000` | `paused`, `parked`, `tick`, `frame` (cancels any in-flight `step` budget) |
| `resume` | any | | `paused: false`, `tick`, `frame` |
| `step` | any | `ticks=1` (`>= 0`), `timeout_ms=10000` | `tick`, `frame`, `parked` |
| `wait` | any | one of `ticks`, `frames`, `until_tick`, `until_frame`; `timeout_ms=30000` | `tick`, `frame`, `timed_out` |
| `screenshot` | any | `path?` (default `harness_shot_<frame>.bmp`), `timeout_ms=5000` | `path`, `width`, `height`, `frame` (captured frame number) |
| `pad` | any | `script`, `append=false` | *(ok only)* |
| `pad_clear` | any | | *(ok only)* |
| `key` | any | `script`, `append=false` **or** `action` (`press`/`hold`/`release`/`clear`/`state`), `keys?`, `ticks?`/`frames?`, `delay=0`, `append=true` | `held`, `steps`, `queued_steps?` |
| `key_clear` | any | | `held: []`, `steps: 0` |
| `xpad` | any | `script`, `append=false` **or** `action` (`press`/`hold`/`set`/`release`/`clear`/`state`), `buttons?`, `lt?`, `rt?`, `lx?`, `ly?`, `rx?`, `ry?`, `ticks?`/`frames?`, `delay=0`, `append=true` | `held` (`{active, buttons, lt, rt, lx, ly, rx, ry}`), `steps`, `queued_steps?` |
| `xpad_clear` | any | | `held` (inactive), `steps: 0` |
| `input_mode` | any | `script_only?` (`false` overrides startup `GOWC_SCRIPT_ONLY=1`; injected inputs still delivered) | `script_only` |
| `settings_get` | any | `name?` | `settings: {<Key>: <int or enum name>}` |
| `settings_set` | any | `name`, `value` | `name`, `value` (int or enum name) |
| `button_icons` | any | `mode?` (`auto`/`xbox`/`keyboard`/`ps`; saved like a setting) | `mode`, `shown` (the set drawn now), `env_override` (`GOWC_ICON_MODE` set: it wins) |
| `var_list` | any | | `vars: [{name, value, env, help}]` |
| `var_get` | any | `name` | `name`, `value` |
| `var_set` | any | `name`, `value` (int/bool) | `name`, `value` |
| `log_tail` | any | `since?`, `max=200` (capped at `2000`) | `lines: [{seq, text}]`, `next` |
| `window` | any | `width?` (`64..16384`), `height?` (`64..16384`), `fullscreen?` | `window_w`, `window_h`, `fullscreen`, `focused` |
| `mem_read` | any | `addr`, `len` (`0..65536`; `len: 0` still validates `addr`) | `addr`, `hex` |
| `mem_write` | game | `addr`, `hex` (empty `hex` still validates `addr`) | `addr`, `len` |
| `peek` | any | `addr`, `type`, `count=1`, `endian="big"` | `values` (or `value` for `cstr`) |
| `poke` | game | `addr`, `type`, `values`, `endian="big"` | `addr`, `len` |
| `call` | game | `addr`, `args=[]` (max 4), `ret="u64"` | `ret` (`null` for `"none"`) |
| `quit` | any | `code=0` | `code` (removes `gowc_harness.json`, then exits) |
| `crash_test` | game | `kind="read"` (`read`, `write`, `div0`, `null_call`), `addr?` | never answers: crashes the game thread on purpose to test crash reports |

Core variables (present in all builds):

| Variable | Env var | Default | Meaning |
|---|---|---|---|
| `fixed_step` | `GOWC_FIXED_STEP` *(first char `'1'`)* | `0` | Every game frame steps `1/60` s regardless of wall-clock time (`gow1`, `gow2`) |
| `mute_paused` | *(none)* | `1` | Mute audio (`sdk/audio.cpp`) while parked by harness pause |
| `fps_limit` | `GOWC_FPS_LIMIT` | `0` (the runner sets `30`) | At most this many frames a second (`platform/rsx/fifo.cpp`), lifted while the game is loading; with `fixed_step` each frame steps `60 / fps_limit` sixtieths of a second |
| `bench_spin_us` | *(none)* | `0` | Self-test busy-wait in microseconds per shown frame on the RSX thread (`0` = off; verifies benchmark regression detection) |

### GOW1 commands and variables (`src/gow1/harness/harness_gow1.cpp`)

All 20 GOW1 commands run on `kGameThread` and are registered before the TCP server starts.

| Command | Arguments | Result fields |
|---|---|---|
| `game_state` | | `game` (`"gow1"`), `level`, `flow_state`, `flow_state_name`, `game_paused`, `controls_locked`, `movie_playing`, `movie_stage`, `movie_name`, `movie_skippable`, `menu_open`, `menu_name` (`"title"`/`"load"`/`"pause"`/`"power_up"`/`"death"`/`"save"`/`""`), `info_popup` (Power Up first-time or in-game pickup/choice popup), `difficulty`, `checkpoint_id`, `checkpoint_load_step`, `checkpoint_valid`, `levels` (`[{slot, name, flags, loading, loaded, active, world_active, areas}]`), `areas`, `level_queue_cmd`, `level_queue_count`, `screen_cover` (`0..1`: max of engine, script, and pending fill fades), `fade_engine`, `fade_engine_left` (s), `fade_script`, `camera_blending` (camera mode ring blend, animated camera, or non-play camera state), `ready` (playing, hero, HUD settled, no movie, level queue idle, no fade), `playable` (`ready`, hero alive, controls unlocked, no `info_popup`, no `camera_blending`), `hero_present`, `hero_pos`, `hero_health`, `hero_health_max`, `hero_magic`, `hero_magic_max`, `red_orbs`; when `hero_present` is true also `hero_facing` (`[x,y,z]`), `hero_vel`, `hero_rage`, `rage_active`, `hero_state`, `hero_flags`, `hero_flags2`, `hero_ctl_flags`, `hero_ctl_locked`, `health_level`, `magic_level`, `blades_level`, `selected_magic`, `magic_levels` (`{lightning, medusa, thunderbolt, raise_dead, berserk}`), `items_owned`, `gorgon_eyes`, `phoenix_feathers`, `muse_keys`, `play_time`, `deaths`, `hit_count`; when camera exists also `camera_pos`, `camera_fwd` (`-row 2` look direction), `camera_fov`, `camera_volume` |
| `hero_warp` | `x`, `y`, `z` (finite; requires hero) | `hero_pos`, `queued: true` (applied on next `player_brain_after` frame) |
| `hero_glide` | `x`, `y`, `z`, `x0?`, `y0?`, `z0?` (default current hero pos), `frames=60` (`1..6000`); requires hero | `from`, `to`, `frames` (moves hero along a line, firing triggers along the way) |
| `hero_set` | at least one of `health`, `magic`, `red_orbs` (`0..60000`), `rage` (`0..100`); requires hero | `hero_health`, `hero_health_max`, `hero_magic`, `hero_magic_max`, `red_orbs`, `hero_rage` |
| `kill_hero` | *(requires hero)* | `hero_health` (`0`) |
| `give_orbs` | `amount` (signed int; clamped to `0..60000`); requires hero | `red_orbs`, `added` |
| `give_item` | `item` (stat ID `3..7, 9, 10, 11, 14` or name `lightning`/`poseidon`, `medusa`, `thunderbolt`/`zeus`, `raise_dead`/`hades`, `berserk`/`artemis`, `trident`, `gorgon_eye`/`health_orb`, `phoenix_feather`/`magic_orb`, `muse_key`), `count=1` (`1..100`, clamped to each stat's cap via `player_stat_max`), `quiet=false` (suppress held pickup banner); requires hero | `item`, `level`, `count`, `items_owned` |
| `hero_upgrade` | at least one 0-based level: `blades` (`0..5`: `0..4` Blades of Chaos Lv1..5, `5` Blades of Athena), `lightning`/`poseidon`, `medusa`, `thunderbolt`/`zeus`, `raise_dead`/`hades`, `berserk`/`artemis` (`0..2`: Lv1..3); clamped to valid ranges; refuses during movies, loading, outside `flow_state 11/12/13`, or without hero; syncs `Game` vars via `player_hud_sync`, clears partial orb counts, and triggers blade/magic WAD reload via `player_items_frame` | `blades_level`, `magic_levels`, `clamped` |
| `creatures` | `filter=""`, `include_dead=false` (legacy `alive_only` still accepted when `include_dead` omitted), `limit=100` (`1..256`) | `total` (matches), `count` (in reply), `creatures: [{name, addr, instance, ai, pos, health, health_max, state, flags, ai_mode, team, active, dist?}]` (returns `total: 0, count: 0, creatures: []` if list uninitialized) |
| `instances` | `filter=""`, `limit=50` (`1..200`), `near_hero?` (optional non-negative finite radius; requires hero; sorted nearest-first) | `total` (matches), `shown` (in reply), `instances: [{name, addr, active, flags, kflags, pos, world, dist?}]` |
| `script_vars` | `include_level=false` | `global_count`, `globals: [{index, name, type, value, raw}]`, `level_next`, `level_records: [{record, level, base, count}]`, and when `include_level=true`: `levels: [{slot, type, value, raw}]` |
| `script_var_get` | `name` (GlobalData, exact) or `slot` (`0..1279`, LevelData) | `scope` (`"global"` or `"level"`), `index` or `slot`, `name` (global only), `type`, `value`, `raw` |
| `script_var_set` | `name` (GlobalData) or `slot` (`0..level_next-1`, LevelData; refuses slots `>= level_next` and string-typed LevelData slots), `value` | Same fields as `script_var_get` with updated value |
| `levels` | | `current`, `slots`, `areas` (`[{slot, name, flags, loading, loaded}]`), `hero?` (`{index, flags, loading, loaded}`), `shell_loaded`, `queue_cmd`, `queue_count`, `queue_paused`, `waiting_for`, `visited` |
| `level_load` | `name` (`1..9` alnum/`_` chars, must be a known GOW1 level WAD; rejects `R_*`), `from=""` (takes precedence over `GOWC_START_FROM`); refuses while a movie plays, when queue count `> 24`, outside `flow_state 3` or `11`, or in `flow_state 11` when hero is missing/dead (`health < 1`) or queue is busy | `level`, `mode` (`"menu_bonus"` in `flow_state 3` or `"playing_fresh"` in `flow_state 11`) |
| `checkpoint_save` | *(requires `flow_state 11`, hero, and initialized game/music/levels/camera; refuses while a movie plays)* | `bytes`, `level` |
| `checkpoint_reload` | *(requires `flow_state 11/12/14`, valid checkpoint, queue count `<= 24`; refuses while a movie plays)* | `reloading: true` |
| `movie_play` | `name` (one of the 67 movies on the disc, e.g. `a01mp01`), `skippable=true`; requires `flow_state 3` or `11`, no movie playing or queued, and room in the Levels heap | `movie`, `skippable` |
| `snapshot_save` | `path` (game-visible output path; requires `flow_state 11`, hero, and initialized game/music/levels/camera; refuses while a movie plays) | `path`, `bytes`, `file_bytes` (`81920`), `level`, `slots`, `hero_costume` (writes full `0x14000`-byte `DATA*.BIN`-compatible image + checksum) |
| `snapshot_load` | `path` (game-visible input path; requires `flow_state 3/11/12/14`, valid `0x14000`-byte image with magic `0xcafebad1` and valid checksum, queue count `<= 24`; refuses while a movie plays) | `loading: true`, `mode` (`"menu_load"` or `"playing_load"`), `from_flow_state`, `level`, `slots`, `hero_costume` (restores via loaded-save flag `g_0053b124 = 1`) |

GOW1 runtime variables (in addition to `fixed_step` and `mute_paused`; see [HARNESS_ENV.md](HARNESS_ENV.md#run-time-harness-variables-and-startup-parsing) for startup env parsing rules):

| Variable | Env var | Default | Meaning |
|---|---|---|---|
| `god` | `GOWC_GOD` | `0` | Refills hero health to max when below 30 (`player_brain_after`; `"0"`/empty = off) |
| `magic` | `GOWC_MAGIC` | `0` | Refills hero magic when below half (`player_brain_after`; `"0"`/empty = off) |
| `hero_log` | `GOWC_HEROLOG` | `0` | Log hero state to stderr every N frames (`0` = off; non-empty env `< 1` or non-numeric defaults to `30`) |
| `auto_qte` | `GOWC_AUTOQTE` | `0` | Auto-complete QTE button and stick-shake prompts (`"0"`/empty = off) |
| `player_dmg` | `GOWC_PLAYER_DMG` | `100` | Player hit damage scale in percent (`100` = 1.0x; env takes a float multiplier like `2.5` -> `250`) |
| `flow_log` | `GOWC_FLOWLOG` | `0` | Log game flow state to stderr every N frames (`0` = off; env parsed via `atoi`, so non-numeric or `<= 0` = `0`) |
| `var_log` | `GOWC_VARGET` | `0` | Log LevelData script variable reads and writes to stderr (`"0"`/empty = off) |
| `countdown_hold` | `GOWC_CD_HOLD` | `0` | Freeze script countdown timers (`"0"`/empty = off) |

### GOW2 commands and variables (`src/gow2/harness/harness_gow2.cpp`)

All 18 GOW2 commands run on `kGameThread` and are registered before the TCP server starts. Commands that change state (`hero_warp`, `hero_set`, `hero_upgrade`, `script_var_set`, `script_fire`, `post_message`, `level_load`, `checkpoint_reload`, `movie_play`, `snapshot_save`, `snapshot_load`) refuse while a movie is playing (`cannot run while a movie is playing` / `a movie is already playing or queued`); `hero_warp`, `hero_set`, `hero_upgrade`, and `script_var_set` also refuse during boot/level-load flow states (`0, 1, 4, 6, 8, 9, 10`) or an active checkpoint read.

| Command | Arguments | Result fields |
|---|---|---|
| `game_state` | | `game` (`"gow2"`), `level`, `zone`, `loaded_levels`, `levels` (`[{slot, name, flags, loading, loaded, started, active, arg}]`), `level_queue_count`, `level_command`, `flow_state`, `flow_state_name` (`13` = `"menu_over_game"`), `game_paused` (engine pause), `controls_locked`, `hero_ctl_locked`, `movie_playing`, `movie_stage`, `movie_name`, `movie_skippable`, `menu_open`, `menu_name` (`"title"`/`"load"`/`"pause"`/`"power_up"`/`"death"`/`"results"`/`"save"`/`""`), `info_popup`, `script_time`, `checkpoint_id`, `has_checkpoint`, `checkpoint_loading`, `screen_cover` (`0..1`: max of engine, script, flow, and pending fill fades), `fade_engine`, `fade_engine_left` (s), `fade_script`, `fade_flow`, `camera_blending` (follow-cam blend, cutscene blend, non-play mode, or active scripted camera object), `camera_present`, `camera_pos`, `camera_focus`, `camera_fov` (final `Camera::fov`, as GOW1), `camera_fov_base` (the follow camera's own value), `ready` (playing, hero, HUD settled, no movie, level queue idle, no checkpoint reload, no fade), `playable` (`ready`, hero alive, controls unlocked, no `info_popup`, no `camera_blending`), `hero_present`, `hero_pos`, `hero_vel`, `hero_facing` (`[x, y, z]`), `hero_health`, `hero_health_max`, `hero_magic`, `hero_magic_max`, `red_orbs`, `hero_rage`, `hero_bar3`, `hero_items`, `hero_state_flags`, `hero_weapon`, `hero_selected_magic`, `gorgon_eyes`, `phoenix_feathers`, `hero_levels` (`{health, magic, bar3, blades, poseidon, cronos, typhon, atlas, medusa, spear, hammer, olympus}`); when `hero_present` is true also `hero_state`, `hero_flags`, `hero_move` |
| `hero_warp` | `x`, `y`, `z`, optional facing `fx`, `fz` (finite); refuses while a movie plays (`cannot run while a movie is playing`), while a level/checkpoint is loading (`cannot warp hero while a level is loading`), or without hero (`no hero`) | `hero_pos`, `hero_facing?` (`[fx, 0, fz]`), `queued: true` (applied on next `player_frame2`) |
| `hero_set` | at least one of `health`, `magic`, `red_orbs` (`0..999999`), `rage` (`0..100`), `items_or` (bitmask), `fill_all` (bool); refuses while a movie plays (`cannot run while a movie is playing`), while a level/checkpoint is loading (`cannot modify hero while a level is loading`), or without hero (`no hero`) | `hero_health`, `hero_health_max`, `hero_magic`, `hero_magic_max`, `red_orbs`, `hero_rage`, `hero_items` |
| `hero_upgrade` | at least one 0-based level: `blades` (`0..5`), `poseidon`/`lightning` (clamped to `2`), `cronos`/`electric`, `typhon`/`wind`, `atlas`/`earth`, `medusa`/`euryale`, `spear`/`bone`, `hammer`, `olympus` (`0..2`); clamped to valid ranges; refuses during movies, loading, outside `flow_state 11/12/13`, or without hero; syncs `Game` vars via `hero_hud_counts2`, clears partial orb counts, and triggers weapon/magic WAD reload via `hero_items_frame2` | `blades_level`, `hero_levels`, `clamped` |
| `instances` | `filter=""`, `exact=false`, `near_hero?` (finite non-negative radius; requires hero; sorted nearest-first), `limit=100` (`1..500`) | `total` (matches), `shown` (in reply), `instances: [{addr, name, pos, local, state, flags, active, dist?}]` |
| `creatures` | `filter=""`, `all_actors=false`, `include_dead=false`, `limit=100` (`1..512`) | `total` (matches), `count` (in reply), `creatures: [{addr, instance, handle, name, pos, health, health_max, is_player, is_creature, state, flags, move}]` |
| `scripts` | `filter=""`, `record?` (`0` or `1`), `limit=100` (`1..500`) | `total`, `scripts: [{addr, record, name, type, enabled, enabled_dynamic, pick, pos, fired_at, instance_name, links}]` (fails if no level scripts loaded) |
| `script_fire` | `name` (exact, case-insensitive), `delay=0.0` (seconds, `>= 0`), `use_hero=false` (pass hero's `ScriptEntity` for `pick == 2` scripts); refuses while a movie plays, outside `flow_state 11` (`script_fire requires flow_state playing (11), currently <n>`), or if timer pool/list uninitialized | `fired`, `names`, `scripts: [{name, addr, record, pick}]`, `use_hero`, `at_time` |
| `script_vars` | `scope="global"` (`"global"` \| `"level"` \| `"all"`), `filter=""`, `record?` (`0` or `1`), `limit=150` (`1..500`) | `total`, `vars: [{scope, slot/index, record?, name?, type, value, raw}]` |
| `script_var_get` | `name` (GlobalData, case-insensitive), or `table` (`1..3`: `1` Internal3, `2` GlobalData, `3` LevelData; refuses table `0`) + `index` (`0..65535`) + optional `record` (`0`/`1`) | Global by name: `scope`, `slot`, `name`, `type`, `value`, `raw`. By table: `table`, `index`, `record?`, `type`, `value` (decodes Internal3 float indices `0x21..0x24`, `0x69..0x6a` as floats), `raw` |
| `script_var_set` | `name` + `value`, or `table` (`1..3`; refuses table `0`) + `index` (`0..65535`) + `value` + optional `as_float`, `record` (`0`/`1`); refuses while a movie plays, while a level/checkpoint is loading (`cannot modify script variables while a level is loading`), and refuses string-typed slots by table/index (use `name` for GlobalData strings; LevelData string slots cannot be written) | Same fields as `script_var_get` with updated value |
| `levels` | | `current`, `start_level`, `wait_level`, `queue_count`, `running_command`, `slots` (`[{slot, name, flags, loading, loaded, started, active, arg}]`), `zone`, `areas`, `hero_slot` |
| `level_load` | `name` (`1..15` alnum/`_` chars; rejects `R_*`; validated against the static 122-entry GOW2 level WAD table without blocking FIOS), `force=false` (bypass `GBL_Global` check); refuses while a movie plays, before boot, outside `flow_state 3` or `11`, and in `flow_state 11` requires hero, no checkpoint reload in progress, initialized slots, idle queue (`running_command == 0`), and room (`queue_count <= 28`) | `level`, `from_flow_state`, `in_gbl_table` |
| `post_message` | `type` (`0..0xffff`), `name` (exact, case-insensitive) or `addr`, optional `a=0`, `b=0`; refuses while a movie plays, outside `flow_state 11`, while the post office is paused (`post office is paused`), or when queue fill `>= 480/512`; caps at 64 targets per call and 480 queued entries | `posted`, `matched`, `capped`, `type` |
| `checkpoint_reload` | *(requires `flow_state 11/12/14`, stored checkpoint, no reload in progress, queue count `< 32`; refuses while a movie plays)* | `restarting: true`, `checkpoint_id`, `from_flow_state` |
| `movie_play` | `name` (one of the 43 movies in `gow2.psarc /_movies`, e.g. `colossuseye`, `introhud`, `atlastitanwar`, `endmovie`), `skippable=true`; requires `flow_state 3` or `11`, no movie playing or queued, idle level queue for `introhud`, and room in the Levels heap (`> 0x34b44f` bytes) | `movie`, `skippable` |
| `snapshot_save` | `path` (game-visible output path; requires `flow_state 11`, hero, no checkpoint load in progress, initialized game/music/levels/follow camera; refuses while a movie plays) | `path`, `bytes`, `file_bytes` (`40960`), `level`, `zone`, `slots`, `hero_index` (writes full `0xa000`-byte `DATA*.BIN`-compatible image + checksum) |
| `snapshot_load` | `path` (game-visible input path; requires `flow_state 3/11/12/14`, valid `0xa000`-byte image with magic `0xcafebad4` and valid checksum, no reload in progress, queue count `< 32`; refuses while a movie plays) | `loading: true`, `mode` (`"menu_load"` or `"playing_load"`), `from_flow_state`, `level`, `zone`, `slots`, `hero_index` (restores via loaded-save flag `g_00577e1c = 1`) |

GOW2 runtime variables (in addition to `fixed_step` and `mute_paused`, defined across `src/gow2/game/`; see [HARNESS_ENV.md](HARNESS_ENV.md#run-time-harness-variables-and-startup-parsing) for startup env parsing rules):

| Variable | Env var | Default | Meaning |
|---|---|---|---|
| `god` | `GOWC_GOD` | `0` | Refills hero health to 100 when alive and below 50 (`player2.cpp`; `"0"`/empty = off) |
| `magic` | `GOWC_MAGIC` | `0` | Refills hero magic to its level cap below half (`player2.cpp`; `"0"`/empty = off) |
| `hero_log` | `GOWC_HEROLOG` | `0` | Print hero debug log to stderr every N player frames (`0` = off; env parsed via `atoi`, non-numeric or `<= 0` = off; `player2.cpp`) |
| `player_dmg` | `GOWC_PLAYER_DMG` | `100` | Player hit damage scale in percent (`100` = 1.0x; env takes a float multiplier like `2.5` -> `250`; `combat_contact2.cpp`) |
| `movie_skip` | `GOWC_MOVIE_SKIP` | `0` | Allow skipping any FMV (honoured both when starting in `script_entities2.cpp` and live inside `movie_run2()` in `movie2.cpp`; env on only when first char is `'1'`) |
| `enemy_idle` | `GOWC_ENEMY_IDLE` | `0` | Enemies stand idle (skip AI think; `"0"`/empty = off; `enemy1_2.cpp`) |
| `foe_hp` | `GOWC_FOE_HP` | `0` | Cap every `Enemy1` health to N when `> 0` (env parsed via `atof`, non-numeric/`<= 0` -> `0`, positive floats rounded with min `1`; `enemy1_2.cpp`) |
| `foe_hp_hurt` | `GOWC_FOE_HP_HURT` | `0` | Apply `foe_hp` cap as damage so health marks trigger (`"0"`/empty = off; `enemy1_2.cpp`) |
| `no_checkpoint` | `GOWC_NO_CHECKPOINT` | `0` | Skip saving a checkpoint on level entry (env on only when first char is `'1'`; `game_flow2.cpp`) |
| `no_load` | `GOWC_NO_LOAD` | `0` | Treat menu Load choice as New Game (`"0"`/empty = off; `game_flow2.cpp`) |

---

## Extending the harness

### Adding a game command

Add the handler to `src/gow1/harness/harness_gow1.cpp` (for GOW1) or `src/gow2/harness/harness_gow2.cpp` (for GOW2). `CMakeLists.txt` discovers `.cpp` files under `src/gow1/` and `src/gow2/` with `GLOB_RECURSE`, so no CMake edit is needed unless you add a new shared library.

```cpp
// In src/gow1/harness/harness_gow1.cpp (inside anonymous namespace):
void cmd_difficulty_set(const Args& in, Reply& out) {
    if (!in.has("difficulty")) {
        out.fail("difficulty_set requires difficulty (0..3)");
        return;
    }
    const int64_t d = in.i64("difficulty", -1);
    if (d < 0 || d > 3) {
        out.fail("difficulty must be in 0..3");
        return;
    }
    at<be<s16>>(g_00505050, 0) = static_cast<s16>(d);
    out.set_int("difficulty", d);
}

// In register_game_commands():
add_command("difficulty_set", Where::kGameThread, cmd_difficulty_set,
            "set GOW1 difficulty (0=Easy, 1=Normal, 2=Hard, 3=Very Hard)");
```

Threading rules:

- Use `Where::kGameThread` for anything that reads or writes game globals, structs, instances, or calls game functions. It executes on the game's main thread inside `game_tick()` between frames (or immediately while paused).
- Use `Where::kAnyThread` only when the handler touches exclusively thread-safe state (atomics, settings, or mutex-protected harness structures).
- Keep `name` (`lower_snake_case`) and `help` as string literals; `add_command` stores their pointers without copying.

### Adding a run-time variable (`harness::Var`)

Replace a one-shot `std::getenv` switch with a `harness::Var` so it still honours the environment variable at startup and can also be flipped live with `var_set`:

```cpp
// Before (read once, cannot change while running):
static const bool skip_movies = std::getenv("GOWC_MOVIE_SKIP") != nullptr;
if (skip_movies) { ... }

// After (at namespace scope so it appears in var_list immediately at boot):
// PC harness (no PS3 counterpart): runtime variable form of GOWC_MOVIE_SKIP
gowc::harness::Var g_var_movie_skip("movie_skip", "GOWC_MOVIE_SKIP", "allow skipping any movie");

// At the hook site (one relaxed atomic load):
if (g_var_movie_skip) { ... }
```

- Declare `Var` at namespace scope (or `static` in a function — function-local vars appear in `var_list` only after the function runs once).
- `Var`'s constructor parses integer env values directly and treats non-empty non-numeric values as `1`. If an older env var takes a float (like `GOWC_PLAYER_DMG`), store an integer scale (e.g. percent) and initialize it once with a static lambda.

### Exposing it in the CLI and MCP

Usually **nothing to do**:

- Any new command is immediately callable via `gowc-harness raw <cmd> key=val` and MCP `gowc_command`, and appears in `help-commands` / `gowc_help`.
- Any new `harness::Var` is immediately visible in `gowc-harness var` and MCP `gowc_var`.

Add a dedicated CLI subcommand in `tools/harness/gowc_harness/cli.py` or MCP tool in `tools/harness/gowc_harness/mcp_server.py` only when a command needs ergonomic flag parsing, host-side file handling, or image encoding.

### Adding a mock handler and a test

To test host-side code without launching the real game:

1. Register the command in `self._commands` inside `tools/harness/gowc_harness/mock_game.py` and implement `self._cmd_<name>(req)`.
2. Add a `unittest` case under `tools/harness/tests/` (for example `test_mock_game.py`, `test_cli.py`, or `test_mcp_server.py`).
3. Run the Python test suite:
   ```sh
   python3 -m unittest discover -s tools/harness/tests
   ```
4. If you changed `src/platform/harness/json.cpp`, also run the native C++ JSON test:
   ```sh
   g++ -std=c++20 -Wall -Wextra -Isrc src/platform/harness/json.cpp src/platform/harness/tests/json_test.cc -o /tmp/json_test && /tmp/json_test
   ```

---

## Safety notes

- **Off by default**: When `GOWC_HARNESS` is unset or `0`, `harness::start()` does nothing, `enabled()` is false, and every hook returns after one atomic load.
- **Loopback only**: The TCP server binds strictly to `127.0.0.1`. Do not forward it over a network.
- **Crash-capable commands**: `call`, `poke`, `mem_write`, and `level_load` can crash or corrupt the running game. `mem_read`/`mem_write`/`peek`/`poke`/`call` validate page protection with `VirtualQuery` before touching memory, but `call` cannot verify calling conventions or parameter types, and bad writes or mid-transition `level_load` calls can still fault.
- **Player install isolation**: The runner builds into `build/harness/cmake/`, deploys to per-port run directories (`build/harness/run/<game>/` or `build/harness/run/<game>-<port>/`), uses its own Wine prefix `build/harness/prefix/`, writes `updates=off` in `gowc.ini`, strips inherited `GOWC_*` environment variables unless passed via `--env` / `env=`, refuses to launch on a port that already answers, records each process's start time (`proc_starttime`) and only ever signals processes provably matching its own PID/start time (and never kills a Wine prefix still used by another live instance), and refuses to touch `~/.local/share/gowc-pc/prefix`. It only reads your PS3 game copy (and optionally reads `~/.local/share/gowc-pc/game/gowc.ini` to locate it); it never writes to the player's installed copy, saves, or prefix.

---

## Troubleshooting

| Symptom | Cause and fix |
|---|---|
| `An instance is already running on port 28771` | Stop the tracked instance (`gowc-harness stop`), check `gowc-harness running`, or pick another `--port`. |
| `Port 28771 on 127.0.0.1 is already in use by an untracked process` or `bind 127.0.0.1:28771 failed` in `gowc.log` | Another process holds the port (`runner.launch` refuses ports that already accept TCP connections). Stop that process or launch with `--port <other>`. |
| `the game thread is not ticking` | A `kGameThread` command timed out (default 10 s), usually during a level load or blocked dialog. Wait for the load to finish or pass a higher `timeout_ms`. |
| `screenshots are not available (headless / null backend)` | You launched with `--headless` (`GOWC_HEADLESS=1`). Relaunch without `--headless` (default off-screen mode supports screenshots). |
| Nothing answers or `launch` fails before ping | Read `build/harness/logs/<game>-<port>.log` and the port's run-directory `gowc.log`. Check for missing disc copy, Proton/umu errors, or an `[exit] crash:` trace. |
| `connection closed by game` / `"crashed": true` | The game crashed: run `gowc-harness crash --text` (MCP `gowc_crash`) for the symbolized stack, then `stop` before the next `launch`. |
| Stale `build/harness/state-<port>.json` | `running` and `stop` check both PID liveness and recorded `proc_starttime`, so exited or recycled PIDs are cleaned up automatically without signalling unrelated processes. |
| Warning: `gamescope not found on PATH; falling back to visible desktop display` | Install `gamescope` for off-screen rendering, or pass `--headless` if you do not need screenshots. |
| Windows: `cannot build: No MSYS2 CLANG64 clang++ found` or `... but not ninja, zlib` | Install MSYS2 and the README's CLANG64 packages (the message names them), or set `GOWC_HARNESS_TOOLCHAIN` to the folder holding `clang++.exe`. |
| Windows: `cannot build: ...\build\harness\cmake was configured for the source folder /src` | The tree comes from the Linux podman build. Delete `build\harness\cmake` and build again. |
| Windows: `This Python (sys.platform='msys') has no Windows API` | Run the harness with a native Windows Python (python.org, or MSYS2 CLANG64's `mingw-w64-clang-x86_64-python`). |
| `Could not locate a God of War Collection PS3 game copy` | Set `GOWC_HARNESS_DISC=/path/to/BCUS98229`, or create `tools/harness/harness.local.json` with `{"disc": "/path/to/BCUS98229"}`. |

---

## Limitations

- **Windows host**: checked under Wine, not yet on a real Windows machine (see [What has been verified on Windows](#what-has-been-verified-on-windows)). `stop` ends only the process it started: a game that `gamesel.exe` started is not tracked. Started from an off-screen `gamesel`, that game opens a console window of its own, because gamesel starts it with no creation flags. Its game window still stays off-screen.
- **`gamesel.exe` differences**: `gamesel` calls `cellPadGetData(0, ...)` inside its 60 Hz menu loop, so `pause`, `step`, `pad`, `screenshot`, and all 25 core commands work. However, it registers no game commands (`game_state`, `hero_warp`, `hero_set`), ignores `fixed_step` (its loop paces by `QueryPerformanceCounter`), plays music with `PlaySoundA` rather than `sdk/audio.cpp` (so `mute_paused` does not silence it), and spawns `gow1.exe`/`gow2.exe` with the inherited environment before exiting (which can collide on `GOWC_HARNESS` port binding).
- **`call` arguments**: Only up to 4 integer/pointer arguments (Windows x64 `RCX`/`RDX`/`R8`/`R9`); floating-point arguments are not supported.
- **First-run overhead**: Building the container image the first time and creating `build/harness/prefix/` on the first launch each add roughly a minute; subsequent runs reuse both.
- **`hero` / `gowc_hero_set` shorthands**: `gowc-harness hero` and MCP `gowc_hero_set` expose `health`, `magic`, and `red_orbs` only; use `raw hero_set` or `gowc_command` for `rage` and GOW2's `items_or`/`fill_all`.
